#include "master_compressor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
constexpr double kRampMs = 10.0;  // on/off crossfade time
}

MasterCompressor::MasterCompressor(double sample_rate)
    : sample_rate_(sample_rate > 0 ? sample_rate : SAMPLE_RATE) {
  ramp_step_ = 1.0 / (kRampMs * 0.001 * sample_rate_);
  UpdateCoefficients();
}

void MasterCompressor::UpdateCoefficients() {
  attack_coef_ = std::exp(-1.0 / (attack_ms_ * 0.001 * sample_rate_));
  release_coef_ = std::exp(-1.0 / (release_ms_ * 0.001 * sample_rate_));
}

double MasterCompressor::CurveDb(double in_db) const {
  const double over = in_db - threshold_db_;
  if (knee_db_ > 0 && 2.0 * std::abs(over) <= knee_db_) {
    // Inside the knee: ease from 1:1 into the full ratio
    const double k = over + knee_db_ / 2.0;
    return in_db + (1.0 / ratio_ - 1.0) * k * k / (2.0 * knee_db_);
  }
  if (over <= 0) return in_db;
  return threshold_db_ + over / ratio_;
}

StereoVal MasterCompressor::Process(StereoVal in) {
  const double target = on_ ? 1.0 : 0.0;
  if (active_ < target)
    active_ = std::min(target, active_ + ramp_step_);
  else if (active_ > target)
    active_ = std::max(target, active_ - ramp_step_);

  if (active_ <= 0.0) {
    // Fully bypassed: start from no reduction next time it's switched on
    gain_db_ = 0.0;
    gain_reduction_db_.store(0.0, std::memory_order_relaxed);
    return in;
  }

  // Stereo-linked detector: the louder channel drives both
  const double peak = std::max(std::abs(in.left), std::abs(in.right));
  const double in_db = 20.0 * std::log10(peak + 1e-12);
  const double target_db = CurveDb(in_db) - in_db;  // <= 0

  // Attack when more reduction is needed, release when less
  const double coef = target_db < gain_db_ ? attack_coef_ : release_coef_;
  gain_db_ = coef * gain_db_ + (1.0 - coef) * target_db;
  gain_reduction_db_.store(gain_db_ * active_, std::memory_order_relaxed);

  const double g = std::pow(10.0, (gain_db_ + makeup_db_) / 20.0);
  const double amount = active_ * mix_;
  return {in.left + amount * (in.left * g - in.left),
          in.right + amount * (in.right * g - in.right)};
}

bool MasterCompressor::SetParam(const std::string &name, double val) {
  auto in = [&](double lo, double hi) { return val >= lo && val <= hi; };
  if (name == "on") {
    on_ = val != 0.0;
  } else if (name == "threshold" || name == "thresh") {
    if (!in(-60, 0)) return false;
    threshold_db_ = val;
  } else if (name == "ratio") {
    if (!in(1, 20)) return false;
    ratio_ = val;
  } else if (name == "attack") {
    if (!in(0.1, 100)) return false;
    attack_ms_ = val;
    UpdateCoefficients();
  } else if (name == "release") {
    if (!in(10, 2000)) return false;
    release_ms_ = val;
    UpdateCoefficients();
  } else if (name == "knee") {
    if (!in(0, 24)) return false;
    knee_db_ = val;
  } else if (name == "makeup") {
    if (!in(0, 24)) return false;
    makeup_db_ = val;
  } else if (name == "mix") {
    if (!in(0, 1)) return false;
    mix_ = val;
  } else {
    return false;
  }
  return true;
}

std::string MasterCompressor::Status() const {
  char buf[160];
  if (!on_) {
    snprintf(buf, sizeof(buf), "master comp: off");
  } else {
    snprintf(buf, sizeof(buf),
             "master comp: thr:%.0f ratio:%.1f att:%.1f rel:%.0f knee:%.0f "
             "makeup:%.1f mix:%.2f GR:%.1fdB",
             threshold_db_, ratio_, attack_ms_, release_ms_, knee_db_,
             makeup_db_, mix_, GainReductionDb());
  }
  return buf;
}

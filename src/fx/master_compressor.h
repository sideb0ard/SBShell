#pragma once

#include <defjams.h>

#include <atomic>
#include <string>

// Stereo-linked bus compressor for the master output ("glue" compression).
//
// Unlike DynamicsProcessor (whose detector only listens to the left
// channel), the detector here follows the louder of the two channels, and
// the same gain goes on both, so the stereo image doesn't shift. Soft-knee
// curve, gain smoothed in dB with separate attack and release, makeup gain,
// and a dry/wet mix for parallel ("New York") compression.
//
// Off by default. Switching it on or off crossfades over ~10 ms, so there's
// no click. All parameters are set from the REPL with
// set mixer:comp:<param> <val>, see SetParam().
class MasterCompressor {
 public:
  explicit MasterCompressor(double sample_rate = SAMPLE_RATE);

  // Audio thread.
  StereoVal Process(StereoVal in);

  // on 0/1, threshold -60..0 dB, ratio 1..20, attack 0.1..100 ms,
  // release 10..2000 ms, knee 0..24 dB, makeup 0..24 dB, mix 0..1.
  // Out-of-range values are ignored. Returns false for an unknown name or
  // an out-of-range value.
  bool SetParam(const std::string &name, double val);

  std::string Status() const;

  // Current gain reduction in dB (0 or negative), for display.
  double GainReductionDb() const {
    return gain_reduction_db_.load(std::memory_order_relaxed);
  }

  // The static compression curve: output level (dB) for an input level (dB),
  // with the current threshold, ratio and knee.
  double CurveDb(double in_db) const;

  bool IsOn() const {
    return on_;
  }

 private:
  void UpdateCoefficients();

  double sample_rate_;

  bool on_{false};
  double threshold_db_{-12.0};
  double ratio_{2.0};
  double attack_ms_{10.0};
  double release_ms_{150.0};
  double knee_db_{6.0};
  double makeup_db_{0.0};
  double mix_{1.0};

  double attack_coef_{0.0};
  double release_coef_{0.0};
  double ramp_step_{0.0};  // per-sample step of the on/off crossfade

  double gain_db_{0.0};  // smoothed gain change (<= 0)
  double active_{0.0};   // 0 = bypassed, 1 = fully on; ramps between
  std::atomic<double> gain_reduction_db_{0.0};
};

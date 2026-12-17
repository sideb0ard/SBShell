#include <fx/stereodelay.h>
#include <mixer.h>
#include <stdio.h>
#include <stdlib.h>

#include <iostream>
#include <memory>
#include <sstream>

extern std::unique_ptr<Mixer> global_mixr;

StereoDelay::StereoDelay() {
  enabled_ = true;
  fb_smoothed_ = m_feedback_percent_;
  wet_smoothed_ = m_wet_mix_;
}

void StereoDelay::Reset() {
  m_left_delay_.ResetDelay();
  m_right_delay_.ResetDelay();
  fading_ = false;
  has_pending_ = false;
  prev_heads_ = cur_heads_;
}

void StereoDelay::SetDelayTimeMs(double delay_ms) {
  if (delay_ms >= 0 && delay_ms <= kMaxDelayLenSecs * 1000) {
    m_delay_time_ms_ = delay_ms;
    Update();
  }
}

void StereoDelay::SetFeedbackPercent(double feedback_percent) {
  if (feedback_percent >= -100 && feedback_percent <= 100) {
    m_feedback_percent_ = feedback_percent;
    Update();
  }
}

void StereoDelay::SetDelayRatio(double delay_ratio) {
  if (delay_ratio > -1 && delay_ratio < 1) {
    m_delay_ratio_ = delay_ratio;
    Update();
  }
}

void StereoDelay::SetWetMix(double wet_mix) {
  if (wet_mix >= 0 && wet_mix <= 1) {
    m_wet_mix_ = wet_mix;
    Update();
  }
}

void StereoDelay::Update() {
  Heads target{};

  if (m_mode_ == DelayMode::tap1 || m_mode_ == DelayMode::tap2) {
    if (m_delay_ratio_ < 0) {
      target.tap_left = -m_delay_ratio_ * m_delay_time_ms_;
      target.tap_right = (1.0 + m_delay_ratio_) * m_delay_time_ms_;
    } else if (m_delay_ratio_ > 0) {
      target.tap_left = (1.0 - m_delay_ratio_) * m_delay_time_ms_;
      target.tap_right = m_delay_ratio_ * m_delay_time_ms_;
    }
    target.left = m_delay_time_ms_;
    target.right = m_delay_time_ms_;
  } else if (m_delay_ratio_ < 0) {
    target.left = -m_delay_ratio_ * m_delay_time_ms_;
    target.right = m_delay_time_ms_;
  } else if (m_delay_ratio_ > 0) {
    target.left = m_delay_time_ms_;
    target.right = m_delay_ratio_ * m_delay_time_ms_;
  } else {
    target.left = m_delay_time_ms_;
    target.right = m_delay_time_ms_;
  }

  m_tap2_left_delay_time_ms_ = target.tap_left;
  m_tap2_right_delay_time_ms_ = target.tap_right;
  SetHeads(target);
}

void StereoDelay::SetHeads(const Heads &target) {
  if (fading_) {
    // finish the current fade first, then fade to the latest target
    pending_heads_ = target;
    has_pending_ = true;
    return;
  }
  if (target != cur_heads_) {
    prev_heads_ = cur_heads_;
    cur_heads_ = target;
    xfade_pos_ = 0;
    fading_ = true;
  }
}

// Read one head, crossfading between its old and new position while a fade
// is running. A head at 0ms means "no delay" and yields zero_val.
double StereoDelay::ReadHead(DDLModule &ddl, double ms_prev, double ms_cur,
                             double zero_val) {
  auto read = [&](double ms) {
    if (ms <= 0) return zero_val;
    return ddl.ReadDelaySamples(ms * (SAMPLE_RATE / 1000.0));
  };
  if (!fading_) return read(ms_cur);
  double x = (double)xfade_pos_ / kXfadeLen;
  return read(ms_prev) * (1.0 - x) + read(ms_cur) * x;
}

bool StereoDelay::ProcessAudio(double *input_left, double *input_right,
                               double *output_left, double *output_right) {
  fb_smoothed_ += smooth_coef_ * (m_feedback_percent_ - fb_smoothed_);
  wet_smoothed_ += smooth_coef_ * (m_wet_mix_ - wet_smoothed_);
  const double fb = fb_smoothed_ / 100.0;
  const double wet = wet_smoothed_;

  double left_delay_out =
      ReadHead(m_left_delay_, prev_heads_.left, cur_heads_.left, 0.0);
  double right_delay_out =
      ReadHead(m_right_delay_, prev_heads_.right, cur_heads_.right, 0.0);

  double left_delay_in = *input_left + left_delay_out * fb;
  double right_delay_in = *input_right + right_delay_out * fb;

  double left_tap2_out = 0.0;
  double right_tap2_out = 0.0;

  switch (m_mode_) {
    case DelayMode::tap1: {
      left_tap2_out = ReadHead(m_left_delay_, prev_heads_.tap_left,
                               cur_heads_.tap_left, 0.0);
      right_tap2_out = ReadHead(m_right_delay_, prev_heads_.tap_right,
                                cur_heads_.tap_right, 0.0);
      break;
    }
    case DelayMode::tap2: {
      left_tap2_out = ReadHead(m_left_delay_, prev_heads_.tap_left,
                               cur_heads_.tap_left, 0.0);
      right_tap2_out = ReadHead(m_right_delay_, prev_heads_.tap_right,
                                cur_heads_.tap_right, 0.0);
      left_delay_in =
          *input_left + (0.5 * left_delay_out + 0.5 * left_tap2_out) * fb;
      right_delay_in =
          *input_right + (0.5 * right_delay_out + 0.5 * right_tap2_out) * fb;
      break;
    }
    case DelayMode::pingpong: {
      left_delay_in = *input_right + right_delay_out * fb;
      right_delay_in = *input_left + left_delay_out * fb;
      break;
    }
    default: {
    }
  }

  // Same as left_delay_out, except a 0ms head passes its input straight
  // through (matching DDLModule::ProcessAudio).
  double left_out =
      ReadHead(m_left_delay_, prev_heads_.left, cur_heads_.left, left_delay_in);
  double right_out = ReadHead(m_right_delay_, prev_heads_.right,
                              cur_heads_.right, right_delay_in);

  m_left_delay_.WriteDelayAndInc(left_delay_in);
  m_right_delay_.WriteDelayAndInc(right_delay_in);

  if (fading_ && ++xfade_pos_ >= kXfadeLen) {
    fading_ = false;
    prev_heads_ = cur_heads_;
    if (has_pending_) {
      has_pending_ = false;
      SetHeads(pending_heads_);
    }
  }

  *output_left = *input_left * (1.0 - wet) + wet * (left_out + left_tap2_out);
  *output_right =
      *input_right * (1.0 - wet) + wet * (right_out + right_tap2_out);

  return true;
}

std::string StereoDelay::Status() {
  std::string mode{};
  switch (m_mode_) {
    case DelayMode::norm:
      mode = "norm";
      break;
    case DelayMode::tap1:
      mode = "tap1";
      break;
    case DelayMode::tap2:
      mode = "tap2";
      break;
    case DelayMode::pingpong:
      mode = "pingpong";
  }
  std::string sync_len{};
  switch (sync_len_) {
    case DelaySyncLen::NO_DELAY:
      sync_len = "none";
      break;
    case DelaySyncLen::QUARTER:
      sync_len = "1/4";
      break;
    case DelaySyncLen::EIGHTH:
      sync_len = "1/8";
      break;
    case DelaySyncLen::SIXTEENTH:
      sync_len = "1/16";
  }
  std::stringstream ss;
  ss << "delay";
  ss << " ms:" << m_delay_time_ms_;
  ss << " fb:" << m_feedback_percent_;
  ss << " rat:" << m_delay_ratio_;
  ss << " mx:" << m_wet_mix_;
  ss << " mode:" << mode;
  ss << " sync:" << sync_;
  ss << " sync_len:" << sync_len;

  return ss.str();
}

StereoVal StereoDelay::Process(StereoVal input) {
  StereoVal output = {};
  ProcessAudio(&input.left, &input.right, &output.left, &output.right);
  return output;
}

void StereoDelay::SetParam(std::string name, double val) {
  if (name == "ms")
    SetDelayTimeMs(val);
  else if (name == "fb")
    SetFeedbackPercent(val);
  else if (name == "rat")
    SetDelayRatio(val);
  else if (name == "mx")
    SetWetMix(val);
  else if (name == "mode")
    SetMode(val);
  else if (name == "sync")
    SetSync(val);
  else if (name == "sync_len")
    SetSyncLen(val);
  else if (name == "reset")
    Reset();
}
void StereoDelay::SetMode(unsigned mode) {
  switch (mode) {
    case (0):
      m_mode_ = DelayMode::norm;
      break;
    case (1):
      m_mode_ = DelayMode::tap1;
      break;
    case (2):
      m_mode_ = DelayMode::tap2;
      break;
    case (3):
      m_mode_ = DelayMode::pingpong;
      break;
  }
  Update();
}

void StereoDelay::SyncTempo() {
  double delay_time_quarter_note_ms = 60 / global_mixr->bpm * 1000;
  if (sync_len_ == DelaySyncLen::QUARTER)
    m_delay_time_ms_ = delay_time_quarter_note_ms;
  else if (sync_len_ == DelaySyncLen::EIGHTH)
    m_delay_time_ms_ = delay_time_quarter_note_ms * 0.5;
  else if (sync_len_ == DelaySyncLen::SIXTEENTH)
    m_delay_time_ms_ = delay_time_quarter_note_ms * 0.25;

  Update();
}

void StereoDelay::SetSync(bool b) {
  sync_ = b;
  if (b) SyncTempo();
}

void StereoDelay::SetSyncLen(unsigned int len) {
  switch (len) {
    case 0:
      sync_len_ = DelaySyncLen::NO_DELAY;
      break;
    case 1:
      sync_len_ = DelaySyncLen::QUARTER;
      break;
    case 2:
      sync_len_ = DelaySyncLen::EIGHTH;
      break;
    case 3:
      sync_len_ = DelaySyncLen::SIXTEENTH;
      break;
  }
  if (sync_) SyncTempo();
}

// ── UI ────────────────────────────────────────────────────────────────────
// Every control a UI shows for this effect (see ui_schema.h).
SBAudio::UiTable<StereoDelay> StereoDelay::UiParams() {
#define P(...) SB_UI_PARAM(StereoDelay, __VA_ARGS__)
#define T(...) SB_UI_TRIGGER(StereoDelay, __VA_ARGS__)
  static constexpr SBAudio::UiDef<StereoDelay> kTable[] = {
      P("ms", "main", "time ms", kLog, 1, 2000, nullptr, s.m_delay_time_ms_),
      P("fb", "main", "feedback %", kSlider, -100, 100, nullptr,
        s.m_feedback_percent_),
      P("rat", "main", "L/R ratio", kSlider, -0.99, 0.99, nullptr,
        s.m_delay_ratio_),
      P("mx", "main", "wet", kSlider, 0, 1, nullptr, s.m_wet_mix_),
      P("mode", "main", "mode", kChoice, 0, 3, "norm|tap1|tap2|pingpong",
        static_cast<int>(s.m_mode_)),
      P("sync", "main", "tempo sync", kToggle, 0, 1, nullptr, s.sync_),
      P("sync_len", "main", "sync length", kChoice, 0, 3, "off|1/4|1/8|1/16",
        static_cast<int>(s.sync_len_)),
      T("reset", "main", "reset")};
#undef P
#undef T
  return kTable;
}

void StereoDelay::CaptureUi(SBAudio::UiState::Fx &out) const {
  SBAudio::CaptureUiParams(*this, UiParams(), out);
}

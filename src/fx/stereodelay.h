#pragma once

#include <defjams.h>
#include <fx/ddlmodule.h>
#include <fx/fx.h>
#include <lfo.h>
#include <stdbool.h>

#include <cmath>

#include "ui_schema.h"

enum DelayMode {

  norm,
  tap1,
  tap2,
  pingpong,
};

enum DelaySyncLen {
  NO_DELAY,
  QUARTER,
  EIGHTH,
  SIXTEENTH,
};

class StereoDelay : public Fx {
 public:
  StereoDelay();
  ~StereoDelay() override = default;
  std::string Status() override;
  StereoVal Process(StereoVal input) override;
  void SetParam(std::string name, double val) override;
  const char *UiType() const override {
    return "delay";
  }
  void CaptureUi(SBAudio::UiState::Fx &out) const override;
  static SBAudio::UiTable<StereoDelay> UiParams();

  void SetMode(unsigned mode);
  void SetDelayTimeMs(double delay_ms);
  void SetFeedbackPercent(double feedback_percent);
  void SetDelayRatio(double delay_ratio);
  void SetWetMix(double wet_mix);

  void SyncTempo();
  void SetSync(bool b);
  void SetSyncLen(unsigned int);

  void Reset();
  void Update();
  bool ProcessAudio(double *input_left, double *input_right,
                    double *output_left, double *output_right);

 private:
  // Read positions (in ms) for the main and tap2 heads, per channel.
  struct Heads {
    double left{0};
    double right{0};
    double tap_left{0};
    double tap_right{0};
    bool operator!=(const Heads &o) const {
      return left != o.left || right != o.right || tap_left != o.tap_left ||
             tap_right != o.tap_right;
    }
  };
  void SetHeads(const Heads &target);
  double ReadHead(DDLModule &ddl, double ms_prev, double ms_cur,
                  double zero_val);

  // Delay time changes crossfade from the old heads to the new ones instead
  // of jumping the read position, which clicks. A change that arrives
  // mid-fade waits in pending_heads_ until the current fade finishes.
  Heads prev_heads_{};
  Heads cur_heads_{};
  Heads pending_heads_{};
  bool has_pending_{false};
  bool fading_{false};
  int xfade_pos_{0};
  static constexpr int kXfadeLen = SAMPLE_RATE / 50;  // 20ms

  // Feedback and wet mix glide to their targets.
  double fb_smoothed_{0};
  double wet_smoothed_{0.5};
  static constexpr double kSmoothTimeSecs = 0.01;
  const double smooth_coef_{1.0 - exp(-1.0 / (kSmoothTimeSecs * SAMPLE_RATE))};

  DDLModule m_left_delay_;
  DDLModule m_right_delay_;
  double m_delay_time_ms_{23};    // 0 - 2000
  double m_feedback_percent_{0};  // -100 - 100
  double m_delay_ratio_{0};
  double m_wet_mix_{0.5};  // 0 - 100
  double m_tap2_left_delay_time_ms_{0};
  double m_tap2_right_delay_time_ms_{0};
  DelayMode m_mode_{DelayMode::norm};
  DelaySyncLen sync_len_{DelaySyncLen::SIXTEENTH};
  bool sync_{false};
};

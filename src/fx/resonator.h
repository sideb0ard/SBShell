#pragma once

#include <fx/ddlmodule.h>
#include <fx/fx.h>

#include <string>

#include "ui_schema.h"

// Resonator: a comb filter tuned to a MIDI note. Whatever goes in rings at
// that pitch and its harmonics - drums turn tuned/metallic, pads pick up a
// drone in key. A one-pole lowpass inside the feedback loop sets brightness
// (like a plucked string, high harmonics die away first).
class Resonator : public Fx {
 public:
  Resonator();
  std::string Status() override;
  StereoVal Process(StereoVal input) override;
  void SetParam(std::string name, double val) override;
  const char* UiType() const override {
    return "resonator";
  }
  void CaptureUi(SBAudio::UiState::Fx& out) const override;
  static SBAudio::UiTable<Resonator> UiParams();

 private:
  // One channel of comb + damping filter.
  struct Comb {
    DDLModule ddl;
    double delay_samples{0};   // current (gliding) loop delay
    double target_samples{0};  // where the glide is heading
    double lp_state{0};        // damping lowpass memory
    double lp_pole{0};         // damping lowpass coefficient
    double fb_gain{0};         // loop feedback gain
    double in_gain{1};         // input scaling to keep levels steady
    double dc_x1{0};           // DC blocker memory
    double dc_y1{0};
    Comb();
  };

  void Update();
  void TuneComb(Comb& c, double note) const;
  double ProcessChannel(Comb& c, double in);

  double note_{57};      // MIDI note (fractional ok), A3 = 220Hz
  double decay_{1.0};    // seconds to fall 60dB
  double damp_{0.2};     // 0 = bright, 1 = dark (cutoff relative to the note)
  double wet_mix_{0.5};  // 0-1
  double glide_ms_{5};   // time to slide to a new note
  double spread_{0};     // cents, right channel detune

  double glide_coef_{1.0};
  Comb left_;
  Comb right_;
};

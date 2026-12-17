#pragma once

#include <defjams.h>
#include <fx/fx.h>
#include <stdbool.h>

#include "ui_schema.h"

class WaveShaper : public Fx {
 public:
  WaveShaper();
  std::string Status() override;
  StereoVal Process(StereoVal input) override;
  void SetParam(std::string name, double val) override;
  const char* UiType() const override {
    return "waveshape";
  }
  void CaptureUi(SBAudio::UiState::Fx& out) const override;
  static SBAudio::UiTable<WaveShaper> UiParams();

 private:
  void Init();
  double ProcessAudio(double input);
  void SetArcTanKPos(double val);
  void SetArcTanKNeg(double val);
  void SetStages(unsigned int val);
  void SetInvertStages(unsigned int val);

 private:
  double m_arc_tan_k_pos;        // 0.10 - 20
  double m_arc_tan_k_neg;        // 0.10 - 20
  unsigned int m_stages;         // 1 - 10
  unsigned int m_invert_stages;  // OFF, ON
};

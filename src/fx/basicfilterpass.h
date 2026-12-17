#pragma once

#include <defjams.h>
#include <filter_ckthreefive.h>
#include <filter_moogladder.h>
#include <filter_sem.h>
#include <fx/fx.h>
#include <lfo.h>
#include <stdbool.h>

#include "ui_schema.h"

enum { LOWPASS, HIGHPASS, ALLPASS, BANDPASS };

class FilterPass : public Fx {
 public:
  FilterPass();
  std::string Status() override;
  StereoVal Process(StereoVal input) override;
  void SetParam(std::string name, double val) override;
  const char* UiType() const override {
    return "filter";
  }
  void CaptureUi(SBAudio::UiState::Fx& out) const override;
  static SBAudio::UiTable<FilterPass> UiParams();

 private:
  void SetLfoActive(int lfo_num, bool b);
  void SetLfoRate(int lfo_num, double val);
  void SetLfoAmp(int lfo_num, double val);
  void SetLfoType(int lfo_num, unsigned int type);
  void Update();

 private:
  // std::unique_ptr<MoogLadder> m_filter_;
  // std::unique_ptr<FilterSem> filter_left_;
  // std::unique_ptr<FilterSem> filter_right_;
  std::unique_ptr<CKThreeFive> filter_left_;
  std::unique_ptr<CKThreeFive> filter_right_;

  LFO m_lfo1_;  // route to freq
  bool m_lfo1_active_{false};

  LFO m_lfo2_;  // route to qv
  bool m_lfo2_active_{false};
};

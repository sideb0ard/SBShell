#include <fx/djeq.h>

#include <iostream>
#include <sstream>

DjEq::DjEq() {
  type_ = fx_type::DJEQ;

  hpf_left_ = std::make_unique<CKThreeFive>();
  hpf_left_->SetType(HPF2);
  hpf_left_->SetFcControl(lo_freq_);
  hpf_left_->SetQControlGUI(1);

  hpf_right_ = std::make_unique<CKThreeFive>();
  hpf_right_->SetType(HPF2);
  hpf_right_->SetFcControl(lo_freq_);
  hpf_right_->SetQControlGUI(1);

  lpf_left_ = std::make_unique<CKThreeFive>();
  lpf_left_->SetType(LPF2);
  lpf_left_->SetFcControl(hi_freq_);
  lpf_left_->SetQControlGUI(1);

  lpf_right_ = std::make_unique<CKThreeFive>();
  lpf_right_->SetType(LPF2);
  lpf_right_->SetFcControl(hi_freq_);
  lpf_right_->SetQControlGUI(1);

  enabled_ = true;
}

StereoVal DjEq::Process(StereoVal input) {
  hpf_left_->Update();
  hpf_right_->Update();
  lpf_left_->Update();
  lpf_right_->Update();

  StereoVal out;
  out.left = gain_ * lpf_left_->DoFilter(hpf_left_->DoFilter(input.left));
  out.right = gain_ * lpf_right_->DoFilter(hpf_right_->DoFilter(input.right));
  return out;
}

void DjEq::SetParam(std::string name, double val) {
  if (name == "lo") {
    lo_freq_ = val;
    hpf_left_->SetFcControl(lo_freq_);
    hpf_right_->SetFcControl(lo_freq_);
  } else if (name == "hi") {
    hi_freq_ = val;
    lpf_left_->SetFcControl(hi_freq_);
    lpf_right_->SetFcControl(hi_freq_);
  } else if (name == "gain") {
    gain_ = val;
  }
}

std::string DjEq::Status() {
  std::stringstream ss;
  ss << "djeq lo(hpf):" << lo_freq_ << "hz  hi(lpf):" << hi_freq_
     << "hz  gain:" << gain_;
  return ss.str();
}

// ── UI ────────────────────────────────────────────────────────────────────
// Every control a UI shows for this effect (see ui_schema.h).
SBAudio::UiTable<DjEq> DjEq::UiParams() {
#define P(...) SB_UI_PARAM(DjEq, __VA_ARGS__)
#define T(...) SB_UI_TRIGGER(DjEq, __VA_ARGS__)
  static constexpr SBAudio::UiDef<DjEq> kTable[] = {
      P("lo", "main", "bass cut Hz", kLog, 20, 2000, nullptr, s.lo_freq_),
      P("hi", "main", "treble cut Hz", kLog, 500, 18000, nullptr, s.hi_freq_),
      P("gain", "main", "gain", kSlider, 0, 2, nullptr, s.gain_)};
#undef P
#undef T
  return kTable;
}

void DjEq::CaptureUi(SBAudio::UiState::Fx& out) const {
  SBAudio::CaptureUiParams(*this, UiParams(), out);
}

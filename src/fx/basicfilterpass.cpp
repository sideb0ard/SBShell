#include <defjams.h>
#include <fx/basicfilterpass.h>
#include <math.h>
#include <stdlib.h>
#include <utils.h>

#include <iostream>
#include <sstream>

FilterPass ::FilterPass() {
  type_ = fx_type::BASICFILTER;
  // m_filter_ = std::make_unique<MoogLadder>();
  // filter_left_ = std::make_unique<FilterSem>();
  filter_left_ = std::make_unique<CKThreeFive>();
  filter_left_->SetFcControl(10000);
  filter_left_->SetQControlGUI(7);
  // filter_right_ = std::make_unique<FilterSem>();
  filter_right_ = std::make_unique<CKThreeFive>();
  filter_right_->SetFcControl(10000);
  filter_right_->SetQControlGUI(7);

  m_lfo1_.m_waveform = SINE;
  m_lfo1_.m_lfo_mode = LFOSYNC;
  m_lfo1_.m_fo = DEFAULT_LFO_RATE;

  m_lfo2_.m_waveform = SINE;
  m_lfo2_.m_lfo_mode = LFOSYNC;
  m_lfo2_.m_fo = DEFAULT_LFO_RATE;

  Update();
  m_lfo1_.StartOscillator();
  m_lfo2_.StartOscillator();

  std::cout << "LFO1 freq is " << m_lfo1_.m_osc_fo << std::endl;
  enabled_ = true;
}

void FilterPass::Update() {
  filter_left_->Update();
  filter_right_->Update();
  m_lfo1_.Update();
  m_lfo2_.Update();
}

std::string FilterPass::Status() {
  std::stringstream ss;
  ss << "freq:" << filter_left_->fc_control_;
  ss << " q:" << filter_left_->q_control_;
  ss << " k:" << filter_left_->GetK();
  ss << " type:" << k_filter_type_names[filter_left_->filter_type_];
  ss << " nlp:" << filter_left_->nlp_;
  ss << " sat:" << filter_left_->saturation_;
  ss << " lfo1_active:" << m_lfo1_active_;
  ss << " lfo1_type:" << m_lfo1_.m_waveform;
  ss << " lfo1_amp:" << m_lfo1_.m_amplitude << "\n";
  ss << "     lfo1_rate:" << m_lfo1_.m_osc_fo;
  ss << " lfo2_active:" << m_lfo2_active_;
  ss << " lfo2_type:" << m_lfo2_.m_waveform;
  ss << " lfo2_amp:" << m_lfo2_.m_amplitude;
  ss << " lfo2_rate:" << m_lfo2_.m_osc_fo;
  return ss.str();
}

StereoVal FilterPass::Process(StereoVal input) {
  // double lfo1_val = 0.0;
  // double lfo2_val = 0.0;

  // if (m_lfo1_active_) {
  //   m_lfo1_.Update();
  //   lfo1_val = m_lfo1_.DoOscillate(NULL);
  //   m_filter_->SetFcMod(lfo1_val * FILTER_FC_MOD_RANGE);
  // }

  // if (m_lfo2_active_) {
  //   m_lfo2_.Update();
  //   lfo2_val = m_lfo2_.DoOscillate(NULL);
  //   m_filter_->SetQControl(bipolar_to_unipolar(lfo2_val));
  // }

  StereoVal output;
  filter_left_->Update();
  filter_right_->Update();
  output.left = filter_left_->DoFilter(input.left);
  output.right = filter_right_->DoFilter(input.right);

  return output;
}

void FilterPass::SetParam(std::string name, double val) {
  if (name == "freq") {
    filter_left_->SetFcControl(val);
    filter_right_->SetFcControl(val);
  } else if (name == "q") {
    filter_left_->SetQControlGUI(val);
    filter_right_->SetQControlGUI(val);
  } else if (name == "type") {
    filter_left_->SetType(val);
    filter_right_->SetType(val);
  } else if (name == "nlp") {
    filter_left_->nlp_ = val;
    filter_right_->nlp_ = val;
  } else if (name == "sat") {
    filter_left_->saturation_ = val;
    filter_right_->saturation_ = val;
  } else if (name == "lfo1_active")
    SetLfoActive(1, val);
  else if (name == "lfo1_type")
    SetLfoType(1, val);
  else if (name == "lfo1_amp")
    SetLfoAmp(1, val);
  else if (name == "lfo1_rate")
    SetLfoRate(1, val);
  else if (name == "lfo2_active")
    SetLfoActive(2, val);
  else if (name == "lfo2_type")
    SetLfoType(2, val);
  else if (name == "lfo2_amp")
    SetLfoAmp(2, val);
  else if (name == "lfo2_rate")
    SetLfoRate(2, val);

  Update();
}

void FilterPass::SetLfoType(int lfo_num, unsigned int type) {
  if (type >= MAX_LFO_OSC) {
    std::cout << "Val out of range - must be < " << MAX_LFO_OSC << std::endl;
    return;
  }
  switch (lfo_num) {
    case (1):
      m_lfo1_.m_waveform = type;
      break;
    case (2):
      m_lfo2_.m_waveform = type;
      break;
    default:
      std::cout << "Only got two LFO's mate - what do you think i am?\n";
  }
}

void FilterPass::SetLfoActive(int lfo_num, bool b) {
  switch (lfo_num) {
    case (1):
      m_lfo1_active_ = b;
      break;
    case (2):
      m_lfo2_active_ = b;
      break;
    default:
      std::cout << "Only got two LFO's mate - what do you think i am?\n";
  }
}

void FilterPass::SetLfoRate(int lfo_num, double val) {
  if (val < MIN_LFO_RATE || val > MAX_LFO_RATE) {
    std::cout << "Val out of range - must be between " << MIN_LFO_RATE
              << " and " << MAX_LFO_RATE << std::endl;
    return;
  }
  switch (lfo_num) {
    case (1):
      m_lfo1_.m_osc_fo = val;
      break;
    case (2):
      m_lfo2_.m_osc_fo = val;
      break;
    default:
      std::cout << "Only got two LFO's mate - what do you think i am?\n";
  }
}

void FilterPass::SetLfoAmp(int lfo_num, double val) {
  if (val < 0. || val > 1.) {
    std::cout << "Val out of range - must be between 0 and 1" << std::endl;
    return;
  }
  switch (lfo_num) {
    case (1):
      m_lfo1_.m_amplitude = val;
      break;
    case (2):
      m_lfo2_.m_amplitude = val;
      break;
    default:
      std::cout << "Only got two LFO's mate - what do you think i am?\n";
  }
}

// ── UI ────────────────────────────────────────────────────────────────────
// Every control a UI shows for this effect (see ui_schema.h).
SBAudio::UiTable<FilterPass> FilterPass::UiParams() {
#define P(...) SB_UI_PARAM(FilterPass, __VA_ARGS__)
#define T(...) SB_UI_TRIGGER(FilterPass, __VA_ARGS__)
  static constexpr SBAudio::UiDef<FilterPass> kTable[] = {
      P("type", "main", "type", kChoice, 0, 8, SBAudio::kUiFilterTypes,
        s.filter_left_->filter_type_),
      P("freq", "main", "cutoff Hz", kLog, 80, 18000, nullptr,
        s.filter_left_->fc_control_),
      P("q", "main", "resonance", kSlider, 1, 10, nullptr,
        s.filter_left_->q_control_),
      P("nlp", "main", "drive (nlp)", kToggle, 0, 1, nullptr,
        s.filter_left_->nlp_),
      P("sat", "main", "saturation", kSlider, 0, 10, nullptr,
        s.filter_left_->saturation_),
      P("lfo1_active", "lfo1 → cutoff", "on", kToggle, 0, 1, nullptr,
        s.m_lfo1_active_),
      P("lfo1_type", "lfo1 → cutoff", "wave", kChoice, 0, 7,
        SBAudio::kUiLfoWaves, s.m_lfo1_.m_waveform),
      P("lfo1_rate", "lfo1 → cutoff", "rate Hz", kLog, 0.02, 20, nullptr,
        s.m_lfo1_.m_osc_fo),
      P("lfo1_amp", "lfo1 → cutoff", "depth", kSlider, 0, 1, nullptr,
        s.m_lfo1_.m_amplitude),
      P("lfo2_active", "lfo2 → q", "on", kToggle, 0, 1, nullptr,
        s.m_lfo2_active_),
      P("lfo2_type", "lfo2 → q", "wave", kChoice, 0, 7, SBAudio::kUiLfoWaves,
        s.m_lfo2_.m_waveform),
      P("lfo2_rate", "lfo2 → q", "rate Hz", kLog, 0.02, 20, nullptr,
        s.m_lfo2_.m_osc_fo),
      P("lfo2_amp", "lfo2 → q", "depth", kSlider, 0, 1, nullptr,
        s.m_lfo2_.m_amplitude)};
#undef P
#undef T
  return kTable;
}

void FilterPass::CaptureUi(SBAudio::UiState::Fx& out) const {
  SBAudio::CaptureUiParams(*this, UiParams(), out);
}

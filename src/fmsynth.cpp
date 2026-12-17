#include <fm_randomizer.h>
#include <fmsynth.h>
#include <math.h>
#include <midi_freq_table.h>
#include <mixer.h>
#include <stdlib.h>
#include <string.h>
#include <utils.h>

#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <nlohmann/json.hpp>

extern std::unique_ptr<Mixer> global_mixr;

namespace SBAudio {

static const char *s_dx_dest_names[] = {"dx_dest_none", "dx_dest_amp_mod",
                                        "dx_dest_vibrato"};

// double (not float) so ratioz() returns clean values like 0.71.
static const double dx_ratios[] = {
    0.5,   0.71,  0.78,  0.87,  1.0,   1.41,  1.57,  1.73,  2.,    2.82,  3.,
    3.14,  3.46,  4.,    4.24,  4.71,  5.,    5.19,  5.65,  6.0,   6.28,  6.92,
    7.,    7.07,  7.85,  8.0,   8.48,  8.65,  9.0,   9.42,  9.89,  10.,   10.38,
    10.99, 11.0,  11.30, 12.0,  12.11, 12.56, 12.72, 13.0,  13.84, 14.0,  14.1,
    14.13, 15.,   15.55, 15.37, 15.70, 16.96, 17.27, 17.30, 18.37, 18.84, 19.03,
    19.78, 20.41, 20.76, 21.20, 21.98, 22.49, 23.53, 24.22, 25.95};
static const int NUM_RATIOS = sizeof(dx_ratios) / sizeof(dx_ratios[0]);

std::vector<double> GetDxRatios() {
  return std::vector<double>(dx_ratios, dx_ratios + NUM_RATIOS);
}

FMSynth::FMSynth() {
  type = FMSYNTH_TYPE;
  active_midi_osc = 1;
  volume = 0.8;

  Reset();

  for (int i = 0; i < MAX_DX_VOICES; i++) {
    voices_[i] = std::make_shared<FMSynthVoice>();
    voices_[i]->InitGlobalParameters(&global_synth_params);
  }

  // use first voice to setup global
  voices_[0]->InitializeModMatrix(&modmatrix);

  for (auto v : voices_) {
    v->SetModMatrixCore(modmatrix.GetModMatrixCore());
  }

  m_last_note_frequency = -1.0;

  PrepareForPlay();

  active = true;
}

void FMSynth::Start() {
  active = true;
}

void FMSynth::Stop() {
  active = false;
  AllNotesOff();
}

std::string FMSynth::Status() {
  std::stringstream ss;
  ss << std::setprecision(2) << std::fixed;
  if (!active || volume == 0)
    ss << ANSI_COLOR_RESET;
  else
    ss << COOL_COLOR_ORANGE;
  ss << "FmSynth(" << m_settings.m_settings_name << ")"
     << " vol:" << volume << " pan:" << pan
     << " algo:" << m_settings.m_voice_mode << ANSI_COLOR_RESET;
  return ss.str();
}

std::string FMSynth::Info() {
  std::stringstream ss;
  ss << std::setprecision(2) << std::fixed;
  char *INSTRUMENT_COLOR_A = (char *)ANSI_COLOR_RESET;
  char *INSTRUMENT_COLOR_B = (char *)ANSI_COLOR_RESET;
  if (active) {
    INSTRUMENT_COLOR_A = (char *)COOL_COLOR_BLUE;
    INSTRUMENT_COLOR_B = (char *)COOL_COLOR_PINK2;
  }

  ss << "\n"
     << ANSI_COLOR_WHITE << "## " << INSTRUMENT_COLOR_B
     << "FM SZYNTHZZZZZZZizzzzer" << ANSI_COLOR_WHITE << " ("
     << INSTRUMENT_COLOR_B << m_settings.m_settings_name << ANSI_COLOR_WHITE
     << ") ####\n";

  ss << ANSI_COLOR_WHITE
     << "## Voice Section ####################################\n";
  ss << INSTRUMENT_COLOR_A;
  ss << "   algo:" << m_settings.m_voice_mode << " vol:" << volume
     << " pan:" << pan << " pitchbend:" << m_settings.m_actual_pitch_bent_val
     << "\n";

  ss << "   midi_osc:" << active_midi_osc
     << " porta:" << m_settings.m_portamento_time_ms
     << " pitchrange:" << m_settings.m_pitchbend_range << "\n";
  ss << "   op4fb:" << m_settings.m_op4_feedback << "\n";

  ss << "   vel2att:" << m_settings.m_velocity_to_attack_scaling
     << " note2dec:" << m_settings.m_note_number_to_decay_scaling
     << " reset2zero:" << m_settings.m_reset_to_zero
     << " legato:" << m_settings.m_legato_mode << "\n";
  ss << "   op1out:" << m_settings.m_op1_output_lvl
     << " op2out:" << m_settings.m_op2_output_lvl
     << " op3out:" << m_settings.m_op3_output_lvl
     << " op4out:" << m_settings.m_op4_output_lvl << "\n\n";

  ss << ANSI_COLOR_WHITE
     << "## Operator 1 ####################################\n";
  ss << INSTRUMENT_COLOR_B;
  ss << "   o1wav: " << k_waveform_names[m_settings.m_op1_waveform] << "("
     << m_settings.m_op1_waveform << ") "
     << " o1rat:" << m_settings.m_op1_ratio
     << " o1det:" << m_settings.m_op1_detune_cents
     << " o1sus:" << m_settings.m_op1_sustain_override
     << "\n   e1att:" << m_settings.m_eg1_attack_ms
     << " e1dec:" << m_settings.m_eg1_decay_ms
     << " e1sus:" << m_settings.m_eg1_sustain_lvl
     << " e1rel:" << m_settings.m_eg1_release_ms << "\n";
  ss << "   op1freq:" << voices_[0]->m_op1.m_osc_fo << "\n\n";

  ss << ANSI_COLOR_WHITE
     << "## Operator 2 ####################################\n";
  ss << INSTRUMENT_COLOR_B;
  ss << "   o2wav: " << k_waveform_names[m_settings.m_op2_waveform] << "("
     << m_settings.m_op2_waveform << ") "
     << " o2rat:" << m_settings.m_op2_ratio
     << " o2det:" << m_settings.m_op2_detune_cents
     << " o2sus:" << m_settings.m_op2_sustain_override
     << "\n   e2att:" << m_settings.m_eg2_attack_ms
     << " e2dec:" << m_settings.m_eg2_decay_ms
     << " e2sus:" << m_settings.m_eg2_sustain_lvl
     << " e2rel:" << m_settings.m_eg2_release_ms << "\n";
  ss << "   op2freq:" << voices_[0]->m_op2.m_osc_fo << "\n\n";

  ss << ANSI_COLOR_WHITE
     << "## Operator 3 ####################################\n";
  ss << INSTRUMENT_COLOR_B;
  ss << "   o3wav: " << k_waveform_names[m_settings.m_op3_waveform] << "("
     << m_settings.m_op3_waveform << ") "
     << " o3rat:" << m_settings.m_op3_ratio
     << " o3det:" << m_settings.m_op3_detune_cents
     << " o3sus:" << m_settings.m_op3_sustain_override
     << "\n   e3att:" << m_settings.m_eg3_attack_ms
     << " e3dec:" << m_settings.m_eg3_decay_ms
     << " e3sus:" << m_settings.m_eg3_sustain_lvl
     << " e3rel:" << m_settings.m_eg3_release_ms << "\n";
  ss << "   op3freq:" << voices_[0]->m_op3.m_osc_fo << "\n\n";

  ss << ANSI_COLOR_WHITE
     << "## Operator 4 ####################################\n";
  ss << INSTRUMENT_COLOR_B;
  ss << "   o4wav: " << k_waveform_names[m_settings.m_op4_waveform] << "("
     << m_settings.m_op4_waveform << ") "
     << " o4rat:" << m_settings.m_op4_ratio
     << " o4det:" << m_settings.m_op4_detune_cents
     << " o4sus:" << m_settings.m_op4_sustain_override
     << "\n   e4att:" << m_settings.m_eg4_attack_ms
     << " e4dec:" << m_settings.m_eg4_decay_ms
     << " e4sus:" << m_settings.m_eg4_sustain_lvl
     << " e4rel:" << m_settings.m_eg4_release_ms << "\n";
  ss << "   op4freq:" << voices_[0]->m_op4.m_osc_fo << "\n\n";

  ss << ANSI_COLOR_WHITE
     << "## LFO Routing ####################################\n";
  ss << INSTRUMENT_COLOR_A;
  ss << "   l1_wav:" << k_lfo_wave_names[m_settings.m_lfo1_waveform] << "("
     << m_settings.m_lfo1_waveform << ")"
     << " l1_int:" << m_settings.m_lfo1_intensity
     << " l1_rate:" << m_settings.m_lfo1_rate << "\n";
  ss << "   l1_dest1:" << s_dx_dest_names[m_settings.m_lfo1_mod_dest1] << "\n";
  ss << "   l1_dest2:" << s_dx_dest_names[m_settings.m_lfo1_mod_dest2] << "\n";
  ss << "   l1_dest3:" << s_dx_dest_names[m_settings.m_lfo1_mod_dest3] << "\n";
  ss << "   l1_dest4:" << s_dx_dest_names[m_settings.m_lfo1_mod_dest4]
     << std::endl;

  return ss.str();
}

StereoVal FMSynth::GenNext(mixer_timing_info tinfo) {
  (void)tinfo;
  if (!active) return (StereoVal){0, 0};

  double accum_out_left = 0.0;
  double accum_out_right = 0.0;

  float mix = 0.25;

  double out_left = 0.0;
  double out_right = 0.0;

  for (auto v : voices_) {
    v->DoVoice(&out_left, &out_right);

    accum_out_left += mix * out_left;
    accum_out_right += mix * out_right;
  }

  pan = fmin(pan, 1.0);
  pan = fmax(pan, -1.0);
  double pan_left = 0.707;
  double pan_right = 0.707;
  calculate_pan_values(pan, &pan_left, &pan_right);

  StereoVal out = {.left = accum_out_left * volume * pan_left,
                   .right = accum_out_right * volume * pan_right};
  out = Effector(out);
  return out;
}

void FMSynth::SetOpFreq(unsigned int op, float val) {
  for (auto v : voices_) {
    switch (op) {
      case 1:
        if (v->m_osc1) v->m_osc1->m_osc_fo = val;
        break;
      case 2:
        if (v->m_osc2) v->m_osc2->m_osc_fo = val;
        break;
      case 3:
        if (v->m_osc3) v->m_osc3->m_osc_fo = val;
        break;
      case 4:
        if (v->m_osc4) v->m_osc4->m_osc_fo = val;
        break;
    }
  }
  m_last_note_frequency = val;
}

void FMSynth::NoteOn(midi_event ev) {
  bool steal_note = true;

  for (auto v : voices_) {
    if (!v->m_note_on) {
      IncrementVoiceTimestamps();
      v->NoteOn(ev.data1, ev.data2, Midi2Freq(ev.data1), m_last_note_frequency);

      m_last_note_frequency = Midi2Freq(ev.data1);
      steal_note = false;
      break;
    }
  }
  if (steal_note) {
    auto v = GetOldestVoice();
    if (v) {
      IncrementVoiceTimestamps();
      v->NoteOn(ev.data1, ev.data2, Midi2Freq(ev.data1), m_last_note_frequency);
    }
    m_last_note_frequency = Midi2Freq(ev.data1);
  }
}

void FMSynth::AllNotesOff() {
  for (auto v : voices_) v->NoteOff(-1);
}

void FMSynth::NoteOff(midi_event ev) {
  for (auto v : voices_) v->NoteOff(ev.data1);
}

void FMSynth::Control(midi_event ev) {
  (void)ev;
}

void FMSynth::PitchBend(midi_event ev) {
  unsigned int data1 = ev.data1;
  unsigned int data2 = ev.data2;
  printf("Pitch bend, babee: %u %u\n", data1, data2);
  m_settings.m_actual_pitch_bent_val =
      (int)((data1 & 0x7F) | ((data2 & 0x7F) << 7));
  printf("ACTUALPitch bend, babee: %u %u\n", data1, data2);

  if (m_settings.m_actual_pitch_bent_val != 8192) {
    double normalized_pitch_bent_val =
        (float)(m_settings.m_actual_pitch_bent_val - 0x2000) / (float)(0x2000);
    double scaley_val =
        // scaleybum(0, 16383, -100, 100, normalized_pitch_bent_val);
        scaleybum(0, 16383, -600, 600, m_settings.m_actual_pitch_bent_val);
    printf("Cents to bend - %f\n", scaley_val);
    for (int i = 0; i < MAX_DX_VOICES; i++) {
      std::cout << i << ": osc1" << std::endl;
      m_settings.m_op1_detune_cents = scaley_val;
      std::cout << i << ": osc2" << std::endl;
      m_settings.m_op1_detune_cents = scaley_val + 2.5;
      std::cout << i << ": osc3" << std::endl;
      m_settings.m_op1_detune_cents = scaley_val;
      std::cout << i << ": osc4" << std::endl;
      m_settings.m_op1_detune_cents = scaley_val + 2.5;
      std::cout << i << ": modmatrix" << std::endl;
      voices_[i]->modmatrix.sources[SOURCE_PITCHBEND] =
          normalized_pitch_bent_val;
    }
  } else {
    for (int i = 0; i < MAX_DX_VOICES; i++) {
      voices_[i]->m_osc1->m_cents = 0;
      voices_[i]->m_osc2->m_cents = 2.5;
      voices_[i]->m_osc3->m_cents = 0;
      voices_[i]->m_osc4->m_cents = 2.5;
    }
  }
}

const std::map<std::string, double> wuurp_preset = {
    {"m_volume_db", 0},
    {"m_voice_mode", 0},
    {"m_portamento_time_ms", 20},
    {"m_pitchbend_range", 12},
    {"m_velocity_to_attack_scaling", 0},
    {"m_note_number_to_decay_scaling", 0},
    {"m_reset_to_zero", 0},
    {"m_legato_mode", 0},

    {"m_lfo1_intensity", 0.199566},
    {"m_lfo1_rate", 0.375},
    {"m_lfo1_waveform", 0},
    {"m_lfo1_mod_dest1", 0},
    {"m_lfo1_mod_dest2", 0},
    {"m_lfo1_mod_dest3", 0},
    {"m_lfo1_mod_dest4", 0},

    {"m_op1_waveform", SINE},
    {"m_op1_ratio", 1},
    {"m_op1_detune_cents", 0},
    {"m_eg1_attack_ms", 20},
    {"m_eg1_decay_ms", 100},
    {"m_eg1_sustain_lvl", 0.7},
    {"m_eg1_release_ms", 78},
    {"m_op1_output_lvl", 99},

    {"m_op2_waveform", SINE},
    {"m_op2_ratio", 1},
    {"m_op2_detune_cents", 0},
    {"m_eg2_attack_ms", 20},
    {"m_eg2_decay_ms", 100},
    {"m_eg2_sustain_lvl", 0.7},
    {"m_eg2_release_ms", 78},
    {"m_op2_output_lvl", 81.61393},

    {"m_op3_waveform", SINE},
    {"m_op3_ratio", 1},
    {"m_op3_detune_cents", 0},
    {"m_eg3_attack_ms", 18},
    {"m_eg3_decay_ms", 90},
    {"m_eg3_sustain_lvl", 0.5},
    {"m_eg3_release_ms", 24},
    {"m_op3_output_lvl", 0},

    {"m_op4_waveform", SINE},
    {"m_op4_ratio", 1},
    {"m_op4_detune_cents", 0},
    {"m_eg4_attack_ms", 20},
    {"m_eg4_decay_ms", 493},
    {"m_eg4_sustain_lvl", 0.537212},
    {"m_eg4_release_ms", 5},
    {"m_op4_output_lvl", 0},
    {"m_op4_feedback", 00},
};

const std::map<std::string, double> default_preset = {
    {"m_volume_db", 0},
    {"m_voice_mode", 0},
    {"m_portamento_time_ms", 0},
    {"m_pitchbend_range", 1},
    {"m_velocity_to_attack_scaling", 0},
    {"m_note_number_to_decay_scaling", 0},
    {"m_reset_to_zero", 0},
    {"m_legato_mode", 0},

    {"m_lfo1_intensity", 1.0},
    {"m_lfo1_rate", 0.5},
    {"m_lfo1_waveform", 0},
    {"m_lfo1_mod_dest1", DX_LFO_DEST_NONE},
    {"m_lfo1_mod_dest2", DX_LFO_DEST_NONE},
    {"m_lfo1_mod_dest3", DX_LFO_DEST_NONE},
    {"m_lfo1_mod_dest4", DX_LFO_DEST_NONE},

    {"m_op1_waveform", SINE},
    {"m_op1_ratio", 1},
    {"m_op1_detune_cents", 0},
    {"m_eg1_attack_ms", 100},
    {"m_eg1_decay_ms", 100},
    {"m_eg1_sustain_lvl", 0.707},
    {"m_eg1_release_ms", 2000},
    {"m_op1_output_lvl", 90},

    {"m_op2_waveform", SINE},
    {"m_op2_ratio", 1},
    {"m_op2_detune_cents", 0},
    {"m_eg2_attack_ms", 100},
    {"m_eg2_decay_ms", 100},
    {"m_eg2_sustain_lvl", 0.707},
    {"m_eg2_release_ms", 2000},
    {"m_op2_output_lvl", 75},

    {"m_op3_waveform", SINE},
    {"m_op3_ratio", 1},
    {"m_op3_detune_cents", 0},
    {"m_eg3_attack_ms", 100},
    {"m_eg3_decay_ms", 100},
    {"m_eg3_sustain_lvl", 0.707},
    {"m_eg3_release_ms", 2000},
    {"m_op3_output_lvl", 75},

    {"m_op4_waveform", SINE},
    {"m_op4_ratio", 1},
    {"m_op4_detune_cents", 0},
    {"m_eg4_attack_ms", 100},
    {"m_eg4_decay_ms", 100},
    {"m_eg4_sustain_lvl", 0.707},
    {"m_eg4_release_ms", 2000},
    {"m_op4_output_lvl", 75},
    {"m_op4_feedback", 0},
};

void FMSynth::Reset() {
  LoadPreset("default", wuurp_preset);
}

bool FMSynth::PrepareForPlay() {
  for (auto v : voices_) v->PrepareForPlay();

  Update();

  return true;
}

void FMSynth::Update() {
  global_synth_params.voice_params.voice_mode = m_settings.m_voice_mode;
  // op1-3 self-feedback disabled: preset values (m_opN_feedback) are still
  // loaded/saved, just not applied. Restore the /100.0 mapping to re-enable.
  global_synth_params.voice_params.op1_feedback = 0.0;
  global_synth_params.voice_params.op2_feedback = 0.0;
  global_synth_params.voice_params.op3_feedback = 0.0;
  global_synth_params.voice_params.op4_feedback =
      m_settings.m_op4_feedback / 100.0;
  global_synth_params.voice_params.portamento_time_msec =
      m_settings.m_portamento_time_ms;

  global_synth_params.voice_params.osc_fo_pitchbend_mod_range =
      m_settings.m_pitchbend_range;

  global_synth_params.voice_params.lfo1_osc_mod_intensity =
      m_settings.m_lfo1_intensity;

  global_synth_params.osc1_params.amplitude =
      calculate_dx_amp(m_settings.m_op1_output_lvl);
  global_synth_params.osc2_params.amplitude =
      calculate_dx_amp(m_settings.m_op2_output_lvl);
  global_synth_params.osc3_params.amplitude =
      calculate_dx_amp(m_settings.m_op3_output_lvl);
  global_synth_params.osc4_params.amplitude =
      calculate_dx_amp(m_settings.m_op4_output_lvl);

  global_synth_params.osc1_params.fo_ratio = m_settings.m_op1_ratio;
  global_synth_params.osc2_params.fo_ratio = m_settings.m_op2_ratio;
  global_synth_params.osc3_params.fo_ratio = m_settings.m_op3_ratio;
  global_synth_params.osc4_params.fo_ratio = m_settings.m_op4_ratio;

  global_synth_params.osc1_params.waveform = m_settings.m_op1_waveform;
  global_synth_params.osc2_params.waveform = m_settings.m_op2_waveform;
  global_synth_params.osc3_params.waveform = m_settings.m_op3_waveform;
  global_synth_params.osc4_params.waveform = m_settings.m_op4_waveform;

  global_synth_params.osc1_params.cents = m_settings.m_op1_detune_cents;
  global_synth_params.osc2_params.cents = m_settings.m_op2_detune_cents;
  global_synth_params.osc3_params.cents = m_settings.m_op3_detune_cents;
  global_synth_params.osc4_params.cents = m_settings.m_op4_detune_cents;

  // EG1
  global_synth_params.eg1_params.attack_time_msec = m_settings.m_eg1_attack_ms;
  global_synth_params.eg1_params.decay_time_msec = m_settings.m_eg1_decay_ms;
  global_synth_params.eg1_params.sustain_level = m_settings.m_eg1_sustain_lvl;
  global_synth_params.eg1_params.release_time_msec =
      m_settings.m_eg1_release_ms;
  global_synth_params.eg1_params.reset_to_zero =
      (bool)m_settings.m_reset_to_zero;
  global_synth_params.eg1_params.legato_mode = (bool)m_settings.m_legato_mode;
  global_synth_params.eg1_params.sustain_override =
      (bool)m_settings.m_op1_sustain_override;

  // EG2
  global_synth_params.eg2_params.attack_time_msec = m_settings.m_eg2_attack_ms;
  global_synth_params.eg2_params.decay_time_msec = m_settings.m_eg2_decay_ms;
  global_synth_params.eg2_params.sustain_level = m_settings.m_eg2_sustain_lvl;
  global_synth_params.eg2_params.release_time_msec =
      m_settings.m_eg2_release_ms;
  global_synth_params.eg2_params.reset_to_zero =
      (bool)m_settings.m_reset_to_zero;
  global_synth_params.eg2_params.legato_mode = (bool)m_settings.m_legato_mode;
  global_synth_params.eg2_params.sustain_override =
      (bool)m_settings.m_op2_sustain_override;

  // EG3
  global_synth_params.eg3_params.attack_time_msec = m_settings.m_eg3_attack_ms;
  global_synth_params.eg3_params.decay_time_msec = m_settings.m_eg3_decay_ms;
  global_synth_params.eg3_params.sustain_level = m_settings.m_eg3_sustain_lvl;
  global_synth_params.eg3_params.release_time_msec =
      m_settings.m_eg3_release_ms;
  global_synth_params.eg3_params.reset_to_zero =
      (bool)m_settings.m_reset_to_zero;
  global_synth_params.eg3_params.legato_mode = (bool)m_settings.m_legato_mode;
  global_synth_params.eg3_params.sustain_override =
      (bool)m_settings.m_op3_sustain_override;

  // EG4
  global_synth_params.eg4_params.attack_time_msec = m_settings.m_eg4_attack_ms;
  global_synth_params.eg4_params.decay_time_msec = m_settings.m_eg4_decay_ms;
  global_synth_params.eg4_params.sustain_level = m_settings.m_eg4_sustain_lvl;
  global_synth_params.eg4_params.release_time_msec =
      m_settings.m_eg4_release_ms;
  global_synth_params.eg4_params.reset_to_zero =
      (bool)m_settings.m_reset_to_zero;
  global_synth_params.eg4_params.legato_mode = (bool)m_settings.m_legato_mode;
  global_synth_params.eg4_params.sustain_override =
      (bool)m_settings.m_op4_sustain_override;

  // LFO1
  global_synth_params.lfo1_params.waveform = m_settings.m_lfo1_waveform;
  global_synth_params.lfo1_params.osc_fo = m_settings.m_lfo1_rate;

  // DCA
  global_synth_params.dca_params.amplitude_db = m_settings.m_volume_db;

  // LFO1 DEST_1_
  if (m_settings.m_lfo1_mod_dest1 == DX_LFO_DEST_NONE) {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC1_OUTPUT_AMP, false);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC1_FO, false);
  } else if (m_settings.m_lfo1_mod_dest1 == DX_LFO_DEST_AMP_MOD) {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC1_OUTPUT_AMP, true);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC1_FO, false);
  } else  // vibrato: LFO bends this operator's pitch
  {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC1_OUTPUT_AMP, false);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC1_FO, true);
  }

  // LFO1 DEST2
  if (m_settings.m_lfo1_mod_dest2 == DX_LFO_DEST_NONE) {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC2_OUTPUT_AMP, false);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC2_FO, false);
  } else if (m_settings.m_lfo1_mod_dest2 == DX_LFO_DEST_AMP_MOD) {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC2_OUTPUT_AMP, true);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC2_FO, false);
  } else  // vibrato: LFO bends this operator's pitch
  {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC2_OUTPUT_AMP, false);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC2_FO, true);
  }

  // LFO1 DEST3
  if (m_settings.m_lfo1_mod_dest3 == DX_LFO_DEST_NONE) {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC3_OUTPUT_AMP, false);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC3_FO, false);
  } else if (m_settings.m_lfo1_mod_dest3 == DX_LFO_DEST_AMP_MOD) {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC3_OUTPUT_AMP, true);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC3_FO, false);
  } else  // vibrato: LFO bends this operator's pitch
  {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC3_OUTPUT_AMP, false);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC3_FO, true);
  }

  // LFO1 DEST4
  if (m_settings.m_lfo1_mod_dest4 == DX_LFO_DEST_NONE) {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC4_OUTPUT_AMP, false);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC4_FO, false);
  } else if (m_settings.m_lfo1_mod_dest4 == DX_LFO_DEST_AMP_MOD) {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC4_OUTPUT_AMP, true);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC4_FO, false);
  } else  // vibrato: LFO bends this operator's pitch
  {
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC4_OUTPUT_AMP, false);
    modmatrix.EnableMatrixRow(SOURCE_LFO1, DEST_OSC4_FO, true);
  }
}

void FMSynth::ResetVoices() {
  for (auto v : voices_) v->Reset();
}

void FMSynth::IncrementVoiceTimestamps() {
  for (auto v : voices_) {
    if (v->m_note_on) v->m_timestamp++;
  }
}

std::shared_ptr<FMSynthVoice> FMSynth::GetOldestVoice() {
  int timestamp = -1;
  std::shared_ptr<FMSynthVoice> found_voice = NULL;
  for (auto v : voices_) {
    if (v->m_note_on && (int)v->m_timestamp > timestamp) {
      found_voice = v;
      timestamp = (int)v->m_timestamp;
    }
  }
  return found_voice;
}

std::shared_ptr<FMSynthVoice> FMSynth::GetOldestVoiceWithNote(int midi_note) {
  int timestamp = -1;
  std::shared_ptr<FMSynthVoice> found_voice = NULL;
  for (auto v : voices_) {
    if (v->CanNoteOff() && (int)v->m_timestamp > timestamp &&
        v->m_midi_note_number == midi_note) {
      found_voice = v;
      timestamp = (int)v->m_timestamp;
    }
  }
  return found_voice;
}

void FMSynth::Randomize() {
  // Seeded once, from rand(), the first time any fmsynth is randomized.
  static thread_local std::mt19937 rng(static_cast<unsigned>(rand()));
  fm_randomizer::Randomize(m_settings, rng);
  Update();
}

namespace {
nlohmann::ordered_json FmSettingsToJson(const SBAudio::fmsynthsettings &s) {
  nlohmann::ordered_json j;
  j["m_lfo1_intensity"] = s.m_lfo1_intensity;
  j["m_lfo1_rate"] = s.m_lfo1_rate;
  j["m_lfo1_waveform"] = s.m_lfo1_waveform;
  j["m_lfo1_mod_dest1"] = s.m_lfo1_mod_dest1;
  j["m_lfo1_mod_dest2"] = s.m_lfo1_mod_dest2;
  j["m_lfo1_mod_dest3"] = s.m_lfo1_mod_dest3;
  j["m_lfo1_mod_dest4"] = s.m_lfo1_mod_dest4;
  j["m_op1_waveform"] = s.m_op1_waveform;
  j["m_op1_ratio"] = s.m_op1_ratio;
  j["m_op1_detune_cents"] = s.m_op1_detune_cents;
  j["m_eg1_attack_ms"] = s.m_eg1_attack_ms;
  j["m_eg1_decay_ms"] = s.m_eg1_decay_ms;
  j["m_eg1_sustain_lvl"] = s.m_eg1_sustain_lvl;
  j["m_eg1_release_ms"] = s.m_eg1_release_ms;
  j["m_op1_output_lvl"] = s.m_op1_output_lvl;
  j["m_op2_waveform"] = s.m_op2_waveform;
  j["m_op2_ratio"] = s.m_op2_ratio;
  j["m_op2_detune_cents"] = s.m_op2_detune_cents;
  j["m_eg2_attack_ms"] = s.m_eg2_attack_ms;
  j["m_eg2_decay_ms"] = s.m_eg2_decay_ms;
  j["m_eg2_sustain_lvl"] = s.m_eg2_sustain_lvl;
  j["m_eg2_release_ms"] = s.m_eg2_release_ms;
  j["m_op2_output_lvl"] = s.m_op2_output_lvl;
  j["m_op3_waveform"] = s.m_op3_waveform;
  j["m_op3_ratio"] = s.m_op3_ratio;
  j["m_op3_detune_cents"] = s.m_op3_detune_cents;
  j["m_eg3_attack_ms"] = s.m_eg3_attack_ms;
  j["m_eg3_decay_ms"] = s.m_eg3_decay_ms;
  j["m_eg3_sustain_lvl"] = s.m_eg3_sustain_lvl;
  j["m_eg3_release_ms"] = s.m_eg3_release_ms;
  j["m_op3_output_lvl"] = s.m_op3_output_lvl;
  j["m_op4_waveform"] = s.m_op4_waveform;
  j["m_op4_ratio"] = s.m_op4_ratio;
  j["m_op4_detune_cents"] = s.m_op4_detune_cents;
  j["m_eg4_attack_ms"] = s.m_eg4_attack_ms;
  j["m_eg4_decay_ms"] = s.m_eg4_decay_ms;
  j["m_eg4_sustain_lvl"] = s.m_eg4_sustain_lvl;
  j["m_eg4_release_ms"] = s.m_eg4_release_ms;
  j["m_op4_output_lvl"] = s.m_op4_output_lvl;
  j["m_op1_feedback"] = s.m_op1_feedback;
  j["m_op2_feedback"] = s.m_op2_feedback;
  j["m_op3_feedback"] = s.m_op3_feedback;
  j["m_op4_feedback"] = s.m_op4_feedback;
  j["m_portamento_time_ms"] = s.m_portamento_time_ms;
  j["m_volume_db"] = s.m_volume_db;
  j["m_pitchbend_range"] = s.m_pitchbend_range;
  j["m_voice_mode"] = s.m_voice_mode;
  j["m_velocity_to_attack_scaling"] = s.m_velocity_to_attack_scaling;
  j["m_note_number_to_decay_scaling"] = s.m_note_number_to_decay_scaling;
  j["m_reset_to_zero"] = s.m_reset_to_zero;
  j["m_legato_mode"] = s.m_legato_mode;
  return j;
}
}  // namespace

void FMSynth::Save(std::string preset) {
  if (preset.empty()) {
    printf("Play tha game, pal, need a name to save yer synth settings with\n");
    return;
  }
  strncpy(m_settings.m_settings_name, preset.c_str(), 256);

  nlohmann::ordered_json root;
  std::ifstream infile(FM_PRESET_FILENAME_JSON);
  if (infile.is_open()) {
    try {
      infile >> root;
    } catch (...) {
      root = nlohmann::ordered_json::object();
    }
  }
  root[preset] = FmSettingsToJson(m_settings);
  std::ofstream outfile(FM_PRESET_FILENAME_JSON);
  outfile << root.dump(2) << "\n";
  printf("FMSynth -- saved preset '%s'\n", preset.c_str());
}

void FMSynth::LoadPreset(std::string preset_name,
                         std::map<std::string, double> preset) {
  strncpy(m_settings.m_settings_name, preset_name.c_str(), 256);
  for (const auto &[key, val] : preset) {
    if (key == "m_lfo1_intensity")
      m_settings.m_lfo1_intensity = val;
    else if (key == "m_lfo1_rate")
      m_settings.m_lfo1_rate = val;
    else if (key == "m_lfo1_waveform")
      m_settings.m_lfo1_waveform = val;

    else if (key == "m_lfo1_mod_dest1")
      m_settings.m_lfo1_mod_dest1 = val;

    else if (key == "m_lfo1_mod_dest2")
      m_settings.m_lfo1_mod_dest2 = val;

    else if (key == "m_lfo1_mod_dest3")
      m_settings.m_lfo1_mod_dest3 = val;

    else if (key == "m_lfo1_mod_dest4")
      m_settings.m_lfo1_mod_dest4 = val;

    else if (key == "m_op1_waveform")
      m_settings.m_op1_waveform = val;

    else if (key == "m_op1_ratio")
      m_settings.m_op1_ratio = val;

    else if (key == "m_op1_detune_cents")
      m_settings.m_op1_detune_cents = val;

    else if (key == "m_eg1_attack_ms")
      m_settings.m_eg1_attack_ms = val;

    else if (key == "m_eg1_decay_ms")
      m_settings.m_eg1_decay_ms = val;

    else if (key == "m_eg1_sustain_lvl")
      m_settings.m_eg1_sustain_lvl = val;

    else if (key == "m_eg1_release_ms")
      m_settings.m_eg1_release_ms = val;

    else if (key == "m_op1_output_lvl")
      m_settings.m_op1_output_lvl = val;

    else if (key == "m_op2_waveform")
      m_settings.m_op2_waveform = val;

    else if (key == "m_op2_ratio")
      m_settings.m_op2_ratio = val;

    else if (key == "m_op2_detune_cents")
      m_settings.m_op2_detune_cents = val;

    else if (key == "m_eg2_attack_ms")
      m_settings.m_eg2_attack_ms = val;

    else if (key == "m_eg2_decay_ms")
      m_settings.m_eg2_decay_ms = val;

    else if (key == "m_eg2_sustain_lvl")
      m_settings.m_eg2_sustain_lvl = val;

    else if (key == "m_eg2_release_ms")
      m_settings.m_eg2_release_ms = val;

    else if (key == "m_op2_output_lvl")
      m_settings.m_op2_output_lvl = val;

    else if (key == "m_op3_waveform")
      m_settings.m_op3_waveform = val;

    else if (key == "m_op3_ratio")
      m_settings.m_op3_ratio = val;

    else if (key == "m_op3_detune_cents")
      m_settings.m_op3_detune_cents = val;

    else if (key == "m_eg3_attack_ms")
      m_settings.m_eg3_attack_ms = val;

    else if (key == "m_eg3_decay_ms")
      m_settings.m_eg3_decay_ms = val;

    else if (key == "m_eg3_sustain_lvl")
      m_settings.m_eg3_sustain_lvl = val;

    else if (key == "m_eg3_release_ms")
      m_settings.m_eg3_release_ms = val;

    else if (key == "m_op3_output_lvl")
      m_settings.m_op3_output_lvl = val;

    else if (key == "m_op4_waveform")
      m_settings.m_op4_waveform = val;

    else if (key == "m_op4_ratio")
      m_settings.m_op4_ratio = val;

    else if (key == "m_op4_detune_cents")
      m_settings.m_op4_detune_cents = val;

    else if (key == "m_eg4_attack_ms")
      m_settings.m_eg4_attack_ms = val;

    else if (key == "m_eg4_decay_ms")
      m_settings.m_eg4_decay_ms = val;
    else if (key == "m_eg4_sustain_lvl")
      m_settings.m_eg4_sustain_lvl = val;
    else if (key == "m_eg4_release_ms")
      m_settings.m_eg4_release_ms = val;
    else if (key == "m_op4_output_lvl")
      m_settings.m_op4_output_lvl = val;
    else if (key == "m_op1_feedback")
      m_settings.m_op1_feedback = val;
    else if (key == "m_op2_feedback")
      m_settings.m_op2_feedback = val;
    else if (key == "m_op3_feedback")
      m_settings.m_op3_feedback = val;
    else if (key == "m_op4_feedback")
      m_settings.m_op4_feedback = val;
    else if (key == "m_portamento_time_ms")
      m_settings.m_portamento_time_ms = val;
    else if (key == "m_volume_db")
      m_settings.m_volume_db = val;
    else if (key == "m_pitchbend_range")
      m_settings.m_pitchbend_range = val;
    else if (key == "m_voice_mode")
      m_settings.m_voice_mode = val;
    else if (key == "m_velocity_to_attack_scaling")
      m_settings.m_velocity_to_attack_scaling = val;
    else if (key == "m_note_number_to_decay_scaling")
      m_settings.m_note_number_to_decay_scaling = val;
    else if (key == "m_reset_to_zero")
      m_settings.m_reset_to_zero = val;
    else if (key == "m_legato_mode")
      m_settings.m_legato_mode = val;
  }
  Update();
}

void FMSynth::SetLFO1Intensity(double val) {
  if (val >= 0.0 && val <= 1.0)
    m_settings.m_lfo1_intensity = val;
  else
    printf("Val has to be between 0.0-1.0\n");
}

void FMSynth::SetLFO1Rate(double val) {
  if (val >= 0.02 && val <= 20.0)
    m_settings.m_lfo1_rate = val;
  else
    printf("Val has to be between 0.02 - 20.0\n");
}

void FMSynth::SetLFO1Waveform(unsigned int val) {
  if (val < MAX_LFO_OSC)
    m_settings.m_lfo1_waveform = val;
  else
    printf("Val has to be between [0-%d]\n", MAX_LFO_OSC);
}

void FMSynth::SetLFO1ModDest(unsigned int mod_dest, unsigned int dest) {
  if (dest > 2) {
    printf("Dest has to be [0-2]\n");
    return;
  }
  switch (mod_dest) {
    case (1):
      m_settings.m_lfo1_mod_dest1 = dest;
      break;
    case (2):
      m_settings.m_lfo1_mod_dest2 = dest;
      break;
    case (3):
      m_settings.m_lfo1_mod_dest3 = dest;
      break;
    case (4):
      m_settings.m_lfo1_mod_dest4 = dest;
      break;
    default:
      printf("Huh?! Only got 4 destinations, brah..\n");
  }
}

void FMSynth::SetOpWaveform(unsigned int op, unsigned int val) {
  if (val >= MAX_OSC) {
    printf("WAV has to be [0-%d)\n", MAX_OSC);
    return;
  }
  switch (op) {
    case (1):
      m_settings.m_op1_waveform = val;
      break;
    case (2):
      m_settings.m_op2_waveform = val;
      break;
    case (3):
      m_settings.m_op3_waveform = val;
      break;
    case (4):
      m_settings.m_op4_waveform = val;
      break;
    default:
      printf("Huh?! Only got 4 operators, brah..\n");
  }
}

void FMSynth::SetOpRatio(unsigned int op, double val) {
  if (val < 0.01 || val > 26) {
    return;
  }
  switch (op) {
    case (1):
      m_settings.m_op1_ratio = val;
      break;
    case (2):
      m_settings.m_op2_ratio = val;
      break;
    case (3):
      m_settings.m_op3_ratio = val;
      break;
    case (4):
      m_settings.m_op4_ratio = val;
      break;
    default:
      printf("Huh?! Only got 4 operators, brah..\n");
  }
}

void FMSynth::SetOpSustain(unsigned int op, bool val) {
  switch (op) {
    case (1):
      m_settings.m_op1_sustain_override = val;
      break;
    case (2):
      m_settings.m_op2_sustain_override = val;
      break;
    case (3):
      m_settings.m_op3_sustain_override = val;
      break;
    case (4):
      m_settings.m_op4_sustain_override = val;
      break;
    default:
      printf("Huh?! Only got 4 operators, brah..\n");
  }
}

void FMSynth::SetOpDetune(unsigned int op, double val) {
  if (val < -100 || val > 100) {
    return;
  }
  switch (op) {
    case (1):
      m_settings.m_op1_detune_cents = val;
      break;
    case (2):
      m_settings.m_op2_detune_cents = val;
      break;
    case (3):
      m_settings.m_op3_detune_cents = val;
      break;
    case (4):
      m_settings.m_op4_detune_cents = val;
      break;
    default:
      printf("Huh?! Only got 4 operators, brah..\n");
  }
}

void FMSynth::SetEGAttackMs(unsigned int eg, double val) {
  if (val < EG_MINTIME_MS || val > EG_MAXTIME_MS) {
    return;
  }
  switch (eg) {
    case (1):
      m_settings.m_eg1_attack_ms = val;
      break;
    case (2):
      m_settings.m_eg2_attack_ms = val;
      break;
    case (3):
      m_settings.m_eg3_attack_ms = val;
      break;
    case (4):
      m_settings.m_eg4_attack_ms = val;
      break;
    default:
      printf("Huh?! Only got 4 operators, brah..\n");
  }
}

void FMSynth::SetEGDecayMs(unsigned int eg, double val) {
  if (val < EG_MINTIME_MS || val > EG_MAXTIME_MS) {
    return;
  }
  switch (eg) {
    case (1):
      m_settings.m_eg1_decay_ms = val;
      break;
    case (2):
      m_settings.m_eg2_decay_ms = val;
      break;
    case (3):
      m_settings.m_eg3_decay_ms = val;
      break;
    case (4):
      m_settings.m_eg4_decay_ms = val;
      break;
    default:
      printf("Huh?! Only got 4 operators, brah..\n");
  }
}

void FMSynth::SetEGReleaseMs(unsigned int eg, double val) {
  if (val < EG_MINTIME_MS || val > EG_MAXTIME_MS) {
    return;
  }
  switch (eg) {
    case (1):
      m_settings.m_eg1_release_ms = val;
      break;
    case (2):
      m_settings.m_eg2_release_ms = val;
      break;
    case (3):
      m_settings.m_eg3_release_ms = val;
      break;
    case (4):
      m_settings.m_eg4_release_ms = val;
      break;
    default:
      printf("Huh?! Only got 4 operators, brah..\n");
  }
}

void FMSynth::SetEGSustainLevel(unsigned int eg, double val) {
  if (val < 0 || val > 1) {
    return;
  }
  switch (eg) {
    case (1):
      m_settings.m_eg1_sustain_lvl = val;
      break;
    case (2):
      m_settings.m_eg2_sustain_lvl = val;
      break;
    case (3):
      m_settings.m_eg3_sustain_lvl = val;
      break;
    case (4):
      m_settings.m_eg4_sustain_lvl = val;
      break;
    default:
      printf("Huh?! Only got 4 operators, brah..\n");
  }
}

void FMSynth::SetOpOutputLevel(unsigned int op, double val) {
  if (val < 0 || val > 99) {
    return;
  }
  switch (op) {
    case (1):
      m_settings.m_op1_output_lvl = val;
      break;
    case (2):
      m_settings.m_op2_output_lvl = val;
      break;
    case (3):
      m_settings.m_op3_output_lvl = val;
      break;
    case (4):
      m_settings.m_op4_output_lvl = val;
      break;
    default:
      printf("Huh?! Only got 4 operators, brah..\n");
  }
}

void FMSynth::SetPortamentoTimeMs(double val) {
  if (val >= 0 && val <= 5000.0)
    m_settings.m_portamento_time_ms = val;
  else
    printf("Val has to be between 0 - 5000.0\n");
}

void FMSynth::SetVolumeDb(double val) {
  if (val >= -96 && val <= 20)
    m_settings.m_volume_db = val;
  else
    printf("Val has to be between -96 and 20\n");
}

void FMSynth::SetPitchbendRange(unsigned int val) {
  if (val <= 12)
    m_settings.m_pitchbend_range = val;
  else
    printf("Val has to be between 0 and 12\n");
}
void FMSynth::SetVoiceMode(unsigned int val) {
  if (val < MAXDX)
    m_settings.m_voice_mode = val;
  else
    printf("Val has to be [0-%d)\n", MAXDX);
}

void FMSynth::SetVelocityToAttackScaling(bool b) {
  m_settings.m_velocity_to_attack_scaling = b;
}
void FMSynth::SetNoteNumberToDecayScaling(bool b) {
  m_settings.m_note_number_to_decay_scaling = b;
}

void FMSynth::SetResetToZero(bool b) {
  m_settings.m_reset_to_zero = b;
}

void FMSynth::SetLegatoMode(bool b) {
  m_settings.m_legato_mode = b;
}

void FMSynth::SetOp1Feedback(double val) {
  if (val >= 0 && val <= 70) m_settings.m_op1_feedback = val;
}

void FMSynth::SetOp2Feedback(double val) {
  if (val >= 0 && val <= 70) m_settings.m_op2_feedback = val;
}

void FMSynth::SetOp3Feedback(double val) {
  if (val >= 0 && val <= 70) m_settings.m_op3_feedback = val;
}

void FMSynth::SetOp4Feedback(double val) {
  if (val >= 0 && val <= 70) m_settings.m_op4_feedback = val;
}

void FMSynth::SetPitchbendFromREPL(double val) {
  if (val < -12 || val > 12) {
    return;
  }

  m_settings.m_actual_pitch_bent_val = val;

  double scaley_val = 0;
  if (m_settings.m_actual_pitch_bent_val != 0) {
    scaley_val =
        scaleybum(-12, 12, -100, 100, m_settings.m_actual_pitch_bent_val);
  }

  m_settings.m_op1_detune_cents = scaley_val;
  m_settings.m_op2_detune_cents = scaley_val + 2.5;
  m_settings.m_op3_detune_cents = scaley_val;
  m_settings.m_op4_detune_cents = scaley_val + 2.5;
}

void FMSynth::SetActiveMidiOsc(int osc_num) {
  if (osc_num >= 1 && osc_num <= 4) active_midi_osc = osc_num;
}
void FMSynth::SetParam(std::string name, double val) {
  if (name == "vol")
    SetVolume(val);
  else if (name == "pan")
    SetPan(val);
  else if (name == "algo")
    SetVoiceMode(val);
  else if (name == "midi_osc")
    SetActiveMidiOsc(val);
  else if (name == "porta")
    SetPortamentoTimeMs(val);
  else if (name == "pitchrange")
    SetPitchbendRange(val);
  else if (name == "pitchbend")
    SetPitchbendFromREPL(val);
  else if (name == "op1fb")
    SetOp1Feedback(val);
  else if (name == "op2fb")
    SetOp2Feedback(val);
  else if (name == "op3fb")
    SetOp3Feedback(val);
  else if (name == "op4fb")
    SetOp4Feedback(val);
  else if (name == "vel2att")
    SetVelocityToAttackScaling(val);
  else if (name == "note2dec")
    SetNoteNumberToDecayScaling(val);
  else if (name == "reset2zero")
    SetResetToZero(val);
  else if (name == "legato")
    SetLegatoMode(val);
  else if (name == "l1_wav")
    SetLFO1Waveform(val);
  else if (name == "l1_int")
    SetLFO1Intensity(val);
  else if (name == "l1_rate")
    SetLFO1Rate(val);

  else if (name == "l1_dest1")
    SetLFO1ModDest(1, val);
  else if (name == "l1_dest2")
    SetLFO1ModDest(2, val);
  else if (name == "l1_dest3")
    SetLFO1ModDest(3, val);
  else if (name == "l1_dest4")
    SetLFO1ModDest(4, val);

  ///// OP11111111111111111
  else if (name == "o1wav")
    SetOpWaveform(1, val);
  else if (name == "o1rat")
    SetOpRatio(1, val);
  else if (name == "o1det")
    SetOpDetune(1, val);
  else if (name == "o1sus")
    SetOpSustain(1, val);
  else if (name == "op1freq")
    SetOpFreq(1, val);

  else if (name == "e1att")
    SetEGAttackMs(1, val);
  else if (name == "e1dec")
    SetEGDecayMs(1, val);
  else if (name == "e1sus")
    SetEGSustainLevel(1, val);
  else if (name == "e1rel")
    SetEGReleaseMs(1, val);

  ///// OP2222222222222222222222
  else if (name == "o2wav")
    SetOpWaveform(2, val);
  else if (name == "o2rat")
    SetOpRatio(2, val);
  else if (name == "o2det")
    SetOpDetune(2, val);
  else if (name == "o2sus")
    SetOpSustain(2, val);
  else if (name == "op2freq")
    SetOpFreq(2, val);

  else if (name == "e2att")
    SetEGAttackMs(2, val);
  else if (name == "e2dec")
    SetEGDecayMs(2, val);
  else if (name == "e2sus")
    SetEGSustainLevel(2, val);
  else if (name == "e2rel")
    SetEGReleaseMs(2, val);

  ///// 33333333333333333
  else if (name == "o3wav")
    SetOpWaveform(3, val);
  else if (name == "o3rat")
    SetOpRatio(3, val);
  else if (name == "o3det")
    SetOpDetune(3, val);
  else if (name == "o3sus")
    SetOpSustain(3, val);
  else if (name == "op3freq")
    SetOpFreq(3, val);

  else if (name == "e3att")
    SetEGAttackMs(3, val);
  else if (name == "e3dec")
    SetEGDecayMs(3, val);
  else if (name == "e3sus")
    SetEGSustainLevel(3, val);
  else if (name == "e3rel")
    SetEGReleaseMs(3, val);

  ///// 44444444444444444
  else if (name == "o4wav")
    SetOpWaveform(4, val);
  else if (name == "o4rat")
    SetOpRatio(4, val);
  else if (name == "o4det")
    SetOpDetune(4, val);
  else if (name == "o4sus")
    SetOpSustain(4, val);
  else if (name == "op4freq")
    SetOpFreq(4, val);

  else if (name == "e4att")
    SetEGAttackMs(4, val);
  else if (name == "e4dec")
    SetEGDecayMs(4, val);
  else if (name == "e4sus")
    SetEGSustainLevel(4, val);
  else if (name == "e4rel")
    SetEGReleaseMs(4, val);

  /// OUTZZZ
  else if (name == "op1out")
    SetOpOutputLevel(1, val);
  else if (name == "op2out")
    SetOpOutputLevel(2, val);
  else if (name == "op3out")
    SetOpOutputLevel(3, val);
  else if (name == "op4out")
    SetOpOutputLevel(4, val);

  Update();
}

}  // namespace SBAudio

// ── UI ────────────────────────────────────────────────────────────────────
// Every control a UI shows for this generator (see ui_schema.h).
namespace SBAudio {
UiTable<FMSynth> FMSynth::UiParams() {
#define P(...) SB_UI_PARAM(FMSynth, __VA_ARGS__)
#define T(...) SB_UI_TRIGGER(FMSynth, __VA_ARGS__)
  static constexpr UiDef<FMSynth> kTable[] = {
      P("algo", "global", "algorithm", kInt, 0, 7, nullptr,
        s.m_settings.m_voice_mode),
      P("porta", "global", "glide ms", kSlider, 0, 2000, nullptr,
        s.m_settings.m_portamento_time_ms),
      P("pitchrange", "global", "bend range", kInt, 0, 12, nullptr,
        s.m_settings.m_pitchbend_range),
      P("legato", "global", "legato", kToggle, 0, 1, nullptr,
        s.m_settings.m_legato_mode),
      P("vel2att", "global", "vel→attack", kToggle, 0, 1, nullptr,
        s.m_settings.m_velocity_to_attack_scaling),
      P("note2dec", "global", "note→decay", kToggle, 0, 1, nullptr,
        s.m_settings.m_note_number_to_decay_scaling),
      P("reset2zero", "global", "reset phase", kToggle, 0, 1, nullptr,
        s.m_settings.m_reset_to_zero),
      P("op4fb", "global", "op4 feedback", kSlider, 0, 70, nullptr,
        s.m_settings.m_op4_feedback),
      P("l1_wav", "lfo", "wave", kChoice, 0, 7, kUiLfoWaves,
        s.m_settings.m_lfo1_waveform),
      P("l1_rate", "lfo", "rate Hz", kLog, 0.02, 20, nullptr,
        s.m_settings.m_lfo1_rate),
      P("l1_int", "lfo", "depth", kSlider, 0, 1, nullptr,
        s.m_settings.m_lfo1_intensity),
      P("l1_dest1", "lfo", "op1", kChoice, 0, 2, "off|tremolo|vibrato",
        s.m_settings.m_lfo1_mod_dest1),
      P("l1_dest2", "lfo", "op2", kChoice, 0, 2, "off|tremolo|vibrato",
        s.m_settings.m_lfo1_mod_dest2),
      P("l1_dest3", "lfo", "op3", kChoice, 0, 2, "off|tremolo|vibrato",
        s.m_settings.m_lfo1_mod_dest3),
      P("l1_dest4", "lfo", "op4", kChoice, 0, 2, "off|tremolo|vibrato",
        s.m_settings.m_lfo1_mod_dest4),
      P("o1wav", "op1", "wave", kChoice, 0, 7, kUiOscWaves,
        s.m_settings.m_op1_waveform),
      P("o1rat", "op1", "ratio", kLog, 0.01, 26, nullptr,
        s.m_settings.m_op1_ratio),
      P("o1det", "op1", "detune ¢", kSlider, -100, 100, nullptr,
        s.m_settings.m_op1_detune_cents),
      P("op1out", "op1", "level", kSlider, 0, 99, nullptr,
        s.m_settings.m_op1_output_lvl),
      P("e1att", "op1", "attack", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg1_attack_ms),
      P("e1dec", "op1", "decay", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg1_decay_ms),
      P("e1sus", "op1", "sustain", kSlider, 0, 1, nullptr,
        s.m_settings.m_eg1_sustain_lvl),
      P("e1rel", "op1", "release", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg1_release_ms),
      P("o1sus", "op1", "hold sustain", kToggle, 0, 1, nullptr,
        s.m_settings.m_op1_sustain_override),
      P("o2wav", "op2", "wave", kChoice, 0, 7, kUiOscWaves,
        s.m_settings.m_op2_waveform),
      P("o2rat", "op2", "ratio", kLog, 0.01, 26, nullptr,
        s.m_settings.m_op2_ratio),
      P("o2det", "op2", "detune ¢", kSlider, -100, 100, nullptr,
        s.m_settings.m_op2_detune_cents),
      P("op2out", "op2", "level", kSlider, 0, 99, nullptr,
        s.m_settings.m_op2_output_lvl),
      P("e2att", "op2", "attack", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg2_attack_ms),
      P("e2dec", "op2", "decay", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg2_decay_ms),
      P("e2sus", "op2", "sustain", kSlider, 0, 1, nullptr,
        s.m_settings.m_eg2_sustain_lvl),
      P("e2rel", "op2", "release", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg2_release_ms),
      P("o2sus", "op2", "hold sustain", kToggle, 0, 1, nullptr,
        s.m_settings.m_op2_sustain_override),
      P("o3wav", "op3", "wave", kChoice, 0, 7, kUiOscWaves,
        s.m_settings.m_op3_waveform),
      P("o3rat", "op3", "ratio", kLog, 0.01, 26, nullptr,
        s.m_settings.m_op3_ratio),
      P("o3det", "op3", "detune ¢", kSlider, -100, 100, nullptr,
        s.m_settings.m_op3_detune_cents),
      P("op3out", "op3", "level", kSlider, 0, 99, nullptr,
        s.m_settings.m_op3_output_lvl),
      P("e3att", "op3", "attack", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg3_attack_ms),
      P("e3dec", "op3", "decay", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg3_decay_ms),
      P("e3sus", "op3", "sustain", kSlider, 0, 1, nullptr,
        s.m_settings.m_eg3_sustain_lvl),
      P("e3rel", "op3", "release", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg3_release_ms),
      P("o3sus", "op3", "hold sustain", kToggle, 0, 1, nullptr,
        s.m_settings.m_op3_sustain_override),
      P("o4wav", "op4", "wave", kChoice, 0, 7, kUiOscWaves,
        s.m_settings.m_op4_waveform),
      P("o4rat", "op4", "ratio", kLog, 0.01, 26, nullptr,
        s.m_settings.m_op4_ratio),
      P("o4det", "op4", "detune ¢", kSlider, -100, 100, nullptr,
        s.m_settings.m_op4_detune_cents),
      P("op4out", "op4", "level", kSlider, 0, 99, nullptr,
        s.m_settings.m_op4_output_lvl),
      P("e4att", "op4", "attack", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg4_attack_ms),
      P("e4dec", "op4", "decay", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg4_decay_ms),
      P("e4sus", "op4", "sustain", kSlider, 0, 1, nullptr,
        s.m_settings.m_eg4_sustain_lvl),
      P("e4rel", "op4", "release", kLog, 1, 5000, nullptr,
        s.m_settings.m_eg4_release_ms),
      P("o4sus", "op4", "hold sustain", kToggle, 0, 1, nullptr,
        s.m_settings.m_op4_sustain_override)};
#undef P
#undef T
  return kTable;
}

void FMSynth::CaptureUi(UiState &out, bool /*include_waveform*/) {
  SoundGenerator::CaptureUi(out, false);  // volume, pan
  CaptureUiParams(*this, UiParams(), out);
}
}  // namespace SBAudio

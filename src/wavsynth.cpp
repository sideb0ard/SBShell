#include <math.h>
#include <wavsynth.h>

#include <algorithm>
#include <cstdlib>
#include <iomanip>
#include <sstream>

#include "defjams.h"
#include "utils.h"

namespace SBAudio {

WavSynth::WavSynth() {
  type = WAVSYNTH_TYPE;
  active = true;

  filter_.SetFcControl(filter_cutoff_);
  filter_.SetQControlGUI(filter_q_);
  filter_.Update();
}

void WavSynth::AddBuffer(std::unique_ptr<FileBuffer> fb) {
  file_buffers_.push_back(std::move(fb));
}

// ─────────────────────────────────────────────────────────────────────────────
// Voice management

int WavSynth::FindFreeVoice(int note) const {
  // 1. Retrigger same note if it's already playing
  for (int i = 0; i < kWavSynthNumVoices; i++)
    if (voices_[i].active && voices_[i].note == note) return i;
  // 2. Find a truly idle voice
  for (int i = 0; i < kWavSynthNumVoices; i++)
    if (!voices_[i].active) return i;
  // 3. Steal a voice that's in release
  for (int i = 0; i < kWavSynthNumVoices; i++)
    if (voices_[i].eg.m_state == RELEASE) return i;
  // 4. Last resort: steal voice 0
  return 0;
}

double WavSynth::CalcIncrement(int note) const {
  if (file_buffers_.empty()) return 1.0;

  // Always use the first buffer as the reference for pitch calculation.
  FileBuffer *ref = file_buffers_[0].get();
  int num_ch = ref->num_channels_;
  size_t total_samples = ref->GetAudioBuffer()->size();
  size_t samples_per_channel = total_samples / (size_t)num_ch;

  if (mode_ == Mode::WAVETABLE) {
    // Cycle through the buffer at the frequency for this note.
    // increment = (samples_in_one_cycle * target_freq / sample_rate) * num_ch
    double freq = 440.0 * pow(2.0, (note - 69) / 12.0);
    return ((double)samples_per_channel * freq / SAMPLE_RATE) * num_ch;
  } else {
    // SAMPLE: pitch-shift relative to root_note_ (1x speed at root).
    double pitch_ratio = pow(2.0, (note - root_note_) / 12.0);
    return pitch_ratio * num_ch;
  }
}

void WavSynth::InitVoice(WavSynthVoice &v, int note, int velocity) {
  v.note = note;
  v.velocity = velocity;
  // Scatter: randomise start position within the buffer on each note-on
  if (scatter_ > 0.0 && !file_buffers_.empty()) {
    auto *buf = file_buffers_[0]->GetAudioBuffer();
    if (buf && !buf->empty()) {
      double r = (double)rand() / (double)RAND_MAX;
      v.read_pos = r * scatter_ * (double)buf->size();
    } else {
      v.read_pos = 0.0;
    }
  } else {
    v.read_pos = 0.0;
  }
  v.increment = CalcIncrement(note);
  v.active = true;

  v.eg.SetEgMode(ANALOG);
  v.eg.SetAttackTimeMsec(attack_ms_);
  v.eg.SetDecayTimeMsec(decay_ms_);
  v.eg.SetSustainLevel(sustain_lvl_);
  v.eg.SetReleaseTimeMsec(release_ms_);
  v.eg.m_output_eg = true;
  v.eg.m_reset_to_zero = true;
  v.eg.StartEg();

  v.morph_eg.SetEgMode(ANALOG);
  v.morph_eg.SetAttackTimeMsec(morph_attack_ms_);
  v.morph_eg.SetDecayTimeMsec(morph_decay_ms_);
  v.morph_eg.SetSustainLevel(morph_sustain_lvl_);
  v.morph_eg.SetReleaseTimeMsec(morph_release_ms_);
  v.morph_eg.m_output_eg = true;
  v.morph_eg.m_reset_to_zero = true;
  v.morph_eg.StartEg();
}

void WavSynth::NoteOn(midi_event ev) {
  if (file_buffers_.empty()) return;
  int idx = FindFreeVoice(ev.data1);
  InitVoice(voices_[idx], ev.data1, ev.data2 > 0 ? ev.data2 : 100);
}

void WavSynth::NoteOff(midi_event ev) {
  for (auto &v : voices_)
    if (v.active && v.note == ev.data1) {
      v.eg.NoteOff();
      v.morph_eg.NoteOff();
      break;
    }
}

void WavSynth::AllNotesOff() {
  for (auto &v : voices_)
    if (v.active) {
      v.eg.NoteOff();
      v.morph_eg.NoteOff();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Audio generation

// Read one stereo sample pair from a buffer at a fractional position.
// Handles mono/stereo and wraps the position within the buffer.
static void ReadSample(const std::vector<double> *buf, int num_ch,
                       double read_pos, double &left_out, double &right_out) {
  int total = (int)buf->size();
  int idx1 = (int)read_pos;
  if (idx1 < 0 || idx1 >= total) {
    left_out = right_out = 0.0;
    return;
  }
  double frac = read_pos - idx1;
  int idx2 = idx1 + num_ch;
  if (idx2 >= total) idx2 = idx1;
  if (num_ch == 1) {
    left_out = (*buf)[idx1] * (1.0 - frac) + (*buf)[idx2] * frac;
    right_out = left_out;
  } else {
    left_out = (*buf)[idx1] * (1.0 - frac) + (*buf)[idx2] * frac;
    right_out = (*buf)[idx1 + 1] * (1.0 - frac) + (*buf)[idx2 + 1] * frac;
  }
}

StereoVal WavSynth::GenNext(mixer_timing_info tinfo) {
  (void)tinfo;

  StereoVal out{0.0, 0.0};
  if (!active || file_buffers_.empty()) return out;

  // Reference buffer (first one) drives loop length / voice lifecycle.
  FileBuffer *ref_fb = file_buffers_[0].get();
  std::vector<double> *ref_buf = ref_fb->GetAudioBuffer();
  if (!ref_buf || ref_buf->empty()) return out;

  int num_ch = ref_fb->num_channels_;
  int ref_total = (int)ref_buf->size();

  int n_bufs = (int)file_buffers_.size();

  for (auto &v : voices_) {
    if (!v.active) continue;

    double amp_env = v.eg.DoEnvelope(nullptr);
    double morph_env = v.morph_eg.DoEnvelope(nullptr);

    if (amp_env == 0.0 && v.eg.m_state == OFFF) {
      v.active = false;
      continue;
    }

    int idx1 = (int)v.read_pos;
    if (idx1 < 0 || idx1 >= ref_total) {
      v.active = false;
      continue;
    }

    // Per-voice morph: base morph_ offset by this voice's morph EG.
    double voice_morph = morph_ + morph_env * morph_env_amt_;
    if (voice_morph < 0.0) voice_morph = 0.0;
    if (voice_morph > 1.0) voice_morph = 1.0;
    double morph_scaled = voice_morph * (n_bufs - 1);
    int buf_a_idx = (int)morph_scaled;
    if (buf_a_idx >= n_bufs - 1) buf_a_idx = n_bufs - 1;
    int buf_b_idx = buf_a_idx + 1 < n_bufs ? buf_a_idx + 1 : buf_a_idx;
    double t = morph_scaled - buf_a_idx;
    std::vector<double> *buf_a = file_buffers_[buf_a_idx]->GetAudioBuffer();
    std::vector<double> *buf_b = file_buffers_[buf_b_idx]->GetAudioBuffer();

    // Phase distortion: warp normalized phase (0..1) before sampling.
    // read_pos advances linearly (correct pitch); sample_pos is the distorted
    // address.
    double norm_phase = v.read_pos / (double)ref_total;
    double dist_norm = norm_phase;
    if (pd_amt_ > 0.0) {
      if (pd_type_ == 0) {
        // Sine warp: periodic, adds harmonics smoothly
        dist_norm = norm_phase + pd_amt_ * 0.5 * sin(norm_phase * TWO_PI);
        dist_norm = dist_norm - floor(dist_norm);  // wrap to 0..1
      } else {
        // Power curve: rushes through start, dwells on end
        dist_norm = pow(norm_phase, 1.0 + pd_amt_ * 4.0);
      }
    }
    double sample_pos = dist_norm * (double)ref_total;

    // Read from both buffers at the distorted position.
    // For buf_b, scale proportionally if it has a different length.
    double la, ra, lb, rb;
    ReadSample(buf_a, num_ch, sample_pos, la, ra);

    if (buf_b != buf_a) {
      int total_b = (int)buf_b->size();
      double pos_b = (total_b > 0)
                         ? sample_pos * (double)total_b / (double)ref_total
                         : sample_pos;
      ReadSample(buf_b, num_ch, pos_b, lb, rb);
    } else {
      lb = la;
      rb = ra;
    }

    double left_samp = la * (1.0 - t) + lb * t;
    double right_samp = ra * (1.0 - t) + rb * t;

    double vel_scale = v.velocity / 127.0;
    out.left += left_samp * amp_env * vel_scale;
    out.right += right_samp * amp_env * vel_scale;

    v.read_pos += v.increment;

    // Skip: randomly jump forward by up to 25% of the buffer
    if (skip_ > 0.0 && ((double)rand() / RAND_MAX) < skip_) {
      double jump = ((double)rand() / RAND_MAX) * (double)ref_total * 0.25;
      v.read_pos += jump;
    }

    if (v.read_pos >= (double)ref_total) {
      if (loop_)
        v.read_pos = fmod(v.read_pos, (double)ref_total);
      else
        v.active = false;
    }
  }

  // Global Moog filter on summed output
  filter_.Update();
  out.left = filter_.DoFilter(out.left);
  out.right = filter_.DoFilter(out.right);

  double pan_left = 0.707, pan_right = 0.707;
  calculate_pan_values(pan, &pan_left, &pan_right);
  out.left *= volume * pan_left;
  out.right *= volume * pan_right;

  return Effector(out);
}

// ─────────────────────────────────────────────────────────────────────────────
// Parameters

void WavSynth::SetParam(std::string name, double val) {
  if (name == "attack") {
    attack_ms_ = val;
  } else if (name == "decay") {
    decay_ms_ = val;
  } else if (name == "sustain") {
    sustain_lvl_ = val;
  } else if (name == "release") {
    release_ms_ = val;
  } else if (name == "cutoff") {
    filter_cutoff_ = val;
    filter_.SetFcControl(filter_cutoff_);
  } else if (name == "q" || name == "resonance") {
    filter_q_ = std::max(1.0, std::min(10.0, val));
    filter_.SetQControlGUI(filter_q_);
  } else if (name == "root") {
    root_note_ = (int)val;
  } else if (name == "loop") {
    loop_ = (val != 0.0);
  } else if (name == "mode") {
    if ((int)val == 0) {
      mode_ = Mode::WAVETABLE;
      loop_ = true;
    } else {
      mode_ = Mode::SAMPLE;
      loop_ = false;
    }
  } else if (name == "morph") {
    morph_ = std::max(0.0, std::min(1.0, val));
  } else if (name == "pd") {
    pd_amt_ = std::max(0.0, std::min(1.0, val));
  } else if (name == "pd_type") {
    pd_type_ = (int)val == 0 ? 0 : 1;
  } else if (name == "scatter") {
    scatter_ = std::max(0.0, std::min(1.0, val));
  } else if (name == "skip") {
    skip_ = std::max(0.0, std::min(1.0, val));
  } else if (name == "menv_amt") {
    morph_env_amt_ = std::max(0.0, std::min(1.0, val));
  } else if (name == "menv_a") {
    morph_attack_ms_ = val;
  } else if (name == "menv_d") {
    morph_decay_ms_ = val;
  } else if (name == "menv_s") {
    morph_sustain_lvl_ = std::max(0.0, std::min(1.0, val));
  } else if (name == "menv_r") {
    morph_release_ms_ = val;
  }
}

void WavSynth::Start() {
  active = true;
}
void WavSynth::Stop() {
  AllNotesOff();
}

// ─────────────────────────────────────────────────────────────────────────────
// Info / Status

std::string WavSynth::Status() {
  std::stringstream ss;
  ss << std::fixed << std::setprecision(2);
  if (!active || volume == 0)
    ss << ANSI_COLOR_RESET;
  else
    ss << COOL_COLOR_BLUE_BLUEPINK2;
  ss << "WavSynth(" << (mode_ == Mode::WAVETABLE ? "wavetable" : "sample")
     << ")"
     << " bufs:" << file_buffers_.size() << " vol:" << volume << " pan:" << pan
     << " cut:" << (int)filter_cutoff_ << " q:" << filter_q_;
  if (mode_ == Mode::WAVETABLE && file_buffers_.size() > 1)
    ss << " morph:" << morph_;
  if (pd_amt_ > 0.0)
    ss << " pd:" << pd_amt_ << "(" << (pd_type_ == 0 ? "sine" : "pow") << ")";
  if (scatter_ > 0.0) ss << " scatter:" << scatter_;
  if (skip_ > 0.0) ss << " skip:" << skip_;
  if (morph_env_amt_ > 0.0)
    ss << " menv:" << morph_env_amt_ << "(a" << (int)morph_attack_ms_ << " d"
       << (int)morph_decay_ms_ << " s" << morph_sustain_lvl_ << " r"
       << (int)morph_release_ms_ << ")";
  ss << ANSI_COLOR_RESET;
  return ss.str();
}

std::string WavSynth::Info() {
  std::stringstream ss;
  ss << std::fixed << std::setprecision(2);
  ss << COOL_COLOR_BLUE_BLUEPINK2 << "## WavSynth ##\n" << ANSI_COLOR_WHITE;
  ss << "  mode:    "
     << (mode_ == Mode::WAVETABLE ? "0 (wavetable)" : "1 (sample)") << "\n";
  if (file_buffers_.empty()) {
    ss << "  bufs:    (none - use add_buf)\n";
  } else {
    for (int i = 0; i < (int)file_buffers_.size(); i++)
      ss << "  buf[" << i << "]:  " << file_buffers_[i]->filename_ << "\n";
  }
  ss << COOL_COLOR_BLUE_BLUEPINK2;
  ss << "  voices:  " << kWavSynthNumVoices << " max";
  int av = 0;
  for (auto &v : voices_)
    if (v.active) av++;
  ss << " (" << av << " active)\n\n";
  ss << "  attack:  " << attack_ms_ << " ms\n";
  ss << "  decay:   " << decay_ms_ << " ms\n";
  ss << "  sustain: " << sustain_lvl_ << "\n";
  ss << "  release: " << release_ms_ << " ms\n\n";
  ss << "  cutoff:  " << filter_cutoff_ << " Hz\n";
  ss << "  q:       " << filter_q_ << "\n\n";
  ss << "  root:    " << root_note_
     << "  (sample mode: MIDI note played at 1x speed)\n";
  ss << "  loop:    " << (loop_ ? "1" : "0") << "\n";
  ss << COOL_COLOR_PINK2;
  if (mode_ == Mode::WAVETABLE && file_buffers_.size() > 1)
    ss << "  morph:   " << morph_ << "  (0.0=buf[0] .. 1.0=buf["
       << file_buffers_.size() - 1 << "])\n";
  ss << "  pd:      " << pd_amt_ << "  (0.0=off .. 1.0=full)\n";
  ss << "  pd_type: " << pd_type_ << "  (0=sine warp, 1=power curve)\n";
  ss << "  scatter: " << scatter_
     << "  (0=always start at 0, 1=random start position)\n";
  ss << "  skip:    " << skip_ << "  (per-sample jump prob; try 0.001-0.02)\n";
  ss << "\n";
  ss << "  menv_amt:" << morph_env_amt_
     << "  (morph EG depth; 0=off, 1=full sweep per voice)\n";
  ss << "  menv_a:  " << morph_attack_ms_ << " ms\n";
  ss << "  menv_d:  " << morph_decay_ms_ << " ms\n";
  ss << "  menv_s:  " << morph_sustain_lvl_
     << "  (0=one-shot sweep, >0=sustain at partial morph)\n";
  ss << "  menv_r:  " << morph_release_ms_ << " ms\n";
  ss << ANSI_COLOR_RESET;
  return ss.str();
}

}  // namespace SBAudio

// ── UI ────────────────────────────────────────────────────────────────────
// Every control a UI shows for this generator (see ui_schema.h).
namespace SBAudio {
UiTable<WavSynth> WavSynth::UiParams() {
#define P(...) SB_UI_PARAM(WavSynth, __VA_ARGS__)
#define T(...) SB_UI_TRIGGER(WavSynth, __VA_ARGS__)
  static constexpr UiDef<WavSynth> kTable[] = {
      P("mode", "global", "mode", kChoice, 0, 1, "wavetable|sample",
        s.mode_ == WavSynth::Mode::SAMPLE ? 1 : 0),
      P("root", "global", "root note", kInt, 0, 127, nullptr, s.root_note_),
      P("loop", "global", "loop", kToggle, 0, 1, nullptr, s.loop_),
      P("attack", "amp env", "attack", kLog, 1, 5000, nullptr, s.attack_ms_),
      P("decay", "amp env", "decay", kLog, 1, 5000, nullptr, s.decay_ms_),
      P("sustain", "amp env", "sustain", kSlider, 0, 1, nullptr,
        s.sustain_lvl_),
      P("release", "amp env", "release", kLog, 1, 5000, nullptr, s.release_ms_),
      P("cutoff", "filter", "cutoff Hz", kLog, 80, 18000, nullptr,
        s.filter_cutoff_),
      P("q", "filter", "resonance", kSlider, 1, 10, nullptr, s.filter_q_),
      P("morph", "wavetable", "morph", kSlider, 0, 1, nullptr, s.morph_),
      P("pd", "wavetable", "phase dist", kSlider, 0, 1, nullptr, s.pd_amt_),
      P("pd_type", "wavetable", "pd type", kChoice, 0, 1,
        "sine warp|power curve", s.pd_type_),
      P("scatter", "wavetable", "scatter", kSlider, 0, 1, nullptr, s.scatter_),
      P("skip", "wavetable", "skip", kSlider, 0, 1, nullptr, s.skip_),
      P("menv_amt", "morph env", "amount", kSlider, 0, 1, nullptr,
        s.morph_env_amt_),
      P("menv_a", "morph env", "attack", kLog, 1, 5000, nullptr,
        s.morph_attack_ms_),
      P("menv_d", "morph env", "decay", kLog, 1, 5000, nullptr,
        s.morph_decay_ms_),
      P("menv_s", "morph env", "sustain", kSlider, 0, 1, nullptr,
        s.morph_sustain_lvl_),
      P("menv_r", "morph env", "release", kLog, 1, 5000, nullptr,
        s.morph_release_ms_)};
#undef P
#undef T
  return kTable;
}

void WavSynth::CaptureUi(UiState &out, bool /*include_waveform*/) {
  SoundGenerator::CaptureUi(out, false);  // volume, pan
  CaptureUiParams(*this, UiParams(), out);
}
}  // namespace SBAudio

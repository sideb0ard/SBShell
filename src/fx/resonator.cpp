#include <fx/resonator.h>

#include <algorithm>
#include <cmath>
#include <sstream>

namespace {

// Lowest note (MIDI 0, ~8.2Hz) needs ~5400 samples; leave headroom.
constexpr double kMaxDelayMs = 200.0;
constexpr double kMinNote = 0;
constexpr double kMaxNote = 127;
constexpr double kMinGlideMs = 1.0;  // any shorter and note changes click

double NoteToFreq(double note) {
  return 440.0 * pow(2.0, (note - 69.0) / 12.0);
}

// Gentle limiter: transparent at normal levels, stops a held note that
// lands right on the resonance from blowing up.
double SoftLimit(double x) {
  return tanh(x);
}

// ~5Hz highpass coefficient for the DC blocker.
const double kDcPole = 1.0 - (2.0 * M_PI * 5.0 / SAMPLE_RATE);

}  // namespace

Resonator::Comb::Comb() : ddl(kMaxDelayMs) {}

Resonator::Resonator() {
  type_ = fx_type::RESONATOR;
  enabled_ = true;
  Update();
  left_.delay_samples = left_.target_samples;
  right_.delay_samples = right_.target_samples;
}

// Works out the delay, damping and feedback for one comb.
//
// damp sets the damping lowpass cutoff as a harmonic of the note (64th
// harmonic at 0 down to the 4th at 1), so it sounds the same on every note
// instead of choking high notes. The lowpass also takes a little level off
// the fundamental each pass; feedback is raised to give that back, so the
// fundamental rings for `decay` seconds and damp mostly changes how fast
// the upper harmonics fade. Feedback is capped below 1 for stability, so at
// high damp with long decays the ring comes out shorter (like a muted
// string).
void Resonator::TuneComb(Comb &c, double note) const {
  double freq = NoteToFreq(note);
  double w = 2.0 * M_PI * freq / SAMPLE_RATE;

  double cutoff_harmonic = 4.0 * pow(16.0, 1.0 - damp_);
  double cutoff = std::min(freq * cutoff_harmonic, 0.45 * SAMPLE_RATE);
  double d = exp(-2.0 * M_PI * cutoff / SAMPLE_RATE);
  c.lp_pole = d;

  // The lowpass delays the fundamental a little too, which would make the
  // comb ring flat - take that off the comb delay.
  double lp_phase = atan2(d * sin(w), 1.0 - d * cos(w));
  double period = SAMPLE_RATE / freq;
  c.target_samples = std::max(1.0, period - lp_phase / w);

  // Lowpass gain at the fundamental: (1-d) / |1 - d e^-jw|
  double lp_mag = (1.0 - d) / sqrt(1.0 - 2.0 * d * cos(w) + d * d);
  double g = pow(10.0, -3.0 * period / (SAMPLE_RATE * decay_)) / lp_mag;
  // The lowpass passes DC at full level, so the loop must stay below 1
  // there or it runs away. (The DC that does build up is removed after the
  // comb, see DcBlock.)
  c.fb_gain = std::min(g, 0.9995);
  // Scale the input so broadband sounds (drums, noise) come out at
  // roughly the level they went in, whatever the decay and damping. Each
  // harmonic k rings with loop gain r_k and passes 1/(1 - r_k^2) of the
  // noise power around it; average that over all harmonics up to Nyquist.
  int harmonics = std::max(1, (int)(period / 2));
  double power = 0;
  for (int k = 1; k <= harmonics; k++) {
    double wk = k * w;
    double r = c.fb_gain * (1.0 - d) / sqrt(1.0 - 2.0 * d * cos(wk) + d * d);
    power += 1.0 / (1.0 - r * r);
  }
  c.in_gain = sqrt(harmonics / power);
}

void Resonator::Update() {
  TuneComb(left_, note_);
  TuneComb(right_, note_ + spread_ / 100.0);
  double glide = std::max(glide_ms_, kMinGlideMs);
  glide_coef_ = 1.0 - exp(-1.0 / (glide / 1000.0 * SAMPLE_RATE));
}

double Resonator::ProcessChannel(Comb &c, double in) {
  c.delay_samples += glide_coef_ * (c.target_samples - c.delay_samples);

  double y = c.ddl.ReadDelaySamples(c.delay_samples);
  c.lp_state = (1.0 - c.lp_pole) * y + c.lp_pole * c.lp_state;
  c.ddl.WriteDelayAndInc(in * c.in_gain + c.fb_gain * c.lp_state);

  // DcBlock: the loop rings at DC as well as at the note; strip it.
  double out = y - c.dc_x1 + kDcPole * c.dc_y1;
  c.dc_x1 = y;
  c.dc_y1 = out;
  return out;
}

StereoVal Resonator::Process(StereoVal input) {
  double wet_l = SoftLimit(ProcessChannel(left_, input.left));
  double wet_r = SoftLimit(ProcessChannel(right_, input.right));
  return {input.left * (1.0 - wet_mix_) + wet_l * wet_mix_,
          input.right * (1.0 - wet_mix_) + wet_r * wet_mix_};
}

void Resonator::SetParam(std::string name, double val) {
  if (name == "note") {
    note_ = std::clamp(val, kMinNote, kMaxNote);
  } else if (name == "decay") {
    decay_ = std::clamp(val, 0.01, 30.0);
  } else if (name == "damp") {
    damp_ = std::clamp(val, 0.0, 1.0);
  } else if (name == "mx") {
    wet_mix_ = std::clamp(val, 0.0, 1.0);
  } else if (name == "glide") {
    glide_ms_ = std::clamp(val, 0.0, 5000.0);
  } else if (name == "spread") {
    spread_ = std::clamp(val, -100.0, 100.0);
  }
  Update();
}

std::string Resonator::Status() {
  std::stringstream ss;
  ss << "resonator note:" << note_ << " decay:" << decay_ << " damp:" << damp_
     << " mx:" << wet_mix_ << " glide:" << glide_ms_ << " spread:" << spread_;
  return ss.str();
}

// ── UI ────────────────────────────────────────────────────────────────────
// Every control a UI shows for this effect (see ui_schema.h).
SBAudio::UiTable<Resonator> Resonator::UiParams() {
#define P(...) SB_UI_PARAM(Resonator, __VA_ARGS__)
#define T(...) SB_UI_TRIGGER(Resonator, __VA_ARGS__)
  static constexpr SBAudio::UiDef<Resonator> kTable[] = {
      P("note", "main", "note", kSlider, kMinNote, kMaxNote, nullptr, s.note_),
      P("decay", "main", "ring s", kLog, 0.01, 30, nullptr, s.decay_),
      P("damp", "main", "damp", kSlider, 0, 1, nullptr, s.damp_),
      P("mx", "main", "wet", kSlider, 0, 1, nullptr, s.wet_mix_),
      P("glide", "main", "glide ms", kSlider, 0, 2000, nullptr, s.glide_ms_),
      P("spread", "main", "spread ¢", kSlider, -100, 100, nullptr, s.spread_)};
#undef P
#undef T
  return kTable;
}

void Resonator::CaptureUi(SBAudio::UiState::Fx &out) const {
  SBAudio::CaptureUiParams(*this, UiParams(), out);
}

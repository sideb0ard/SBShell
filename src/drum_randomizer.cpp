#include "drum_randomizer.h"

#include <algorithm>
#include <cmath>

namespace drum_randomizer {

namespace {

double Uni(std::mt19937 &rng, double lo, double hi) {
  return std::uniform_real_distribution<double>(lo, hi)(rng);
}

// Log-uniform: for frequencies and times, so e.g. 1-3 kHz is as likely as
// 3-9 kHz.
double LogUni(std::mt19937 &rng, double lo, double hi) {
  return std::exp(Uni(rng, std::log(lo), std::log(hi)));
}

bool Chance(std::mt19937 &rng, double p) {
  return Uni(rng, 0.0, 1.0) < p;
}

// Round to something readable in `info` output.
double R1(double v) {
  return std::round(v * 10.0) / 10.0;
}
double R2(double v) {
  return std::round(v * 100.0) / 100.0;
}
double R0(double v) {
  return std::round(v);
}

}  // namespace

const std::vector<std::string> &PartNames() {
  static const std::vector<std::string> names{"bd",  "sd",  "hh",  "oh", "cp",
                                              "fm1", "fm2", "fm3", "lz"};
  return names;
}

bool IsPart(const std::string &part) {
  const auto &n = PartNames();
  return std::find(n.begin(), n.end(), part) != n.end();
}

void RandomizeBd(SBAudio::BdSettings &s, std::mt19937 &rng) {
  s.frequency = R1(Uni(rng, 38, 65));
  s.attack = R1(Uni(rng, 0.5, 3));
  // Tight 808-ish thump through to long boom.
  s.decay = R0(LogUni(rng, 250, 1100));
  s.osc1_waveform = SINE;
  s.osc2_waveform = Chance(rng, 0.2) ? TRI : SINE;
  s.detune_cents = Chance(rng, 0.3) ? R0(Uni(rng, 2, 12)) : 0;
  s.hard_sync = false;
  s.tone = R0(LogUni(rng, 1200, 6000));
  s.q = R1(Uni(rng, 0.7, 2.5));

  // Main (slow) pitch drop, in semitones.
  s.pitch_env_range = R0(Uni(rng, 6, 30));
  // Fast transient sweep: the "knock". Off for a softer, rounder kick.
  if (Chance(rng, 0.6)) {
    s.pitch_env2_range = R0(Uni(rng, 20, 90));
    s.pitch_env2_attack = R1(Uni(rng, 0.5, 3));
    s.pitch_env2_decay = R0(LogUni(rng, 15, std::min(150.0, s.decay / 3)));
  } else {
    s.pitch_env2_range = 0;
  }

  // Click/beater noise.
  s.noise_enabled = Chance(rng, 0.25) ? 1 : 0;
  s.noise_vol = R2(Uni(rng, 0.1, 0.4));
  s.noise_attack = 0.5;
  s.ntone = R0(LogUni(rng, 3000, 12000));
  s.nq = R1(Uni(rng, 0.7, 2));

  // Chirp: short downward sweep on the attack.
  s.chirp_enabled = Chance(rng, 0.3) ? 1 : 0;
  s.chirp_start_freq = R0(LogUni(rng, 1500, 4500));
  s.chirp_end_freq = R0(LogUni(rng, 120, 400));
  s.chirp_decay = R0(Uni(rng, 5, 25));
  s.chirp_amp = R2(Uni(rng, 0.15, 0.4));

  // FM: adds growl/body. Modulator decays before the kick does.
  s.mod_enabled = Chance(rng, 0.2) ? 1 : 0;
  s.mod_freq = R0(s.frequency * Uni(rng, 1.5, 4));
  s.mod_index = R0(Uni(rng, 50, 250));
  s.mod_decay = R0(LogUni(rng, 30, s.decay * 0.6));

  s.use_distortion = Chance(rng, 0.3);
  s.distortion_threshold = R2(Uni(rng, 0.4, 0.8));
}

void RandomizeSd(SBAudio::SdSettings &s, std::mt19937 &rng) {
  s.frequency = R0(Uni(rng, 140, 260));
  s.lo_osc_waveform = SINE;
  s.hi_osc_waveform = NOISE;
  s.hi_ratio = R2(Uni(rng, 0.5, 1.6));
  s.attack = R1(Uni(rng, 1, 3));
  s.decay = R0(LogUni(rng, 60, 300));

  // Snares (the wires): the noise. Tone is the noise filter cutoff.
  s.noise_vol = R2(Uni(rng, 0.45, 0.95));
  s.noise_attack = R1(Uni(rng, 1, 3));
  s.noise_decay = R0(LogUni(rng, 30, 250));
  s.tone = R0(LogUni(rng, 1500, 9000));

  // Upward pitch blip on the body; mostly subtle, sometimes a big zap.
  s.pitch_eg_depth =
      Chance(rng, 0.15) ? R0(Uni(rng, 30, 60)) : R0(Uni(rng, 4, 20));
  s.pitch_eg_decay = R0(Uni(rng, 8, std::min(40.0, s.decay / 2)));

  s.parallel_sat_enabled = 1;
  s.parallel_sat_drive = R2(Uni(rng, 2, 8));
  s.parallel_sat_blend = R2(Uni(rng, 0.1, 0.5));
  s.distortion_threshold = R2(Uni(rng, 0.3, 0.7));
}

void RandomizeHat(SBAudio::HhSettings &s, bool open, std::mt19937 &rng) {
  s.attack = R1(open ? Uni(rng, 0.5, 5) : Uni(rng, 0.5, 2));
  s.decay = R0(open ? LogUni(rng, 150, 600) : LogUni(rng, 25, 90));
  s.sqamp = R2(Uni(rng, 0.3, 0.7));
  // The band-pass sets the hat's pitch/colour; the high-pass (kept below
  // it, as Update() requires) takes out the clank.
  s.midf = R0(LogUni(rng, 7000, 12500));
  s.midf_q = R1(Uni(rng, 1, 5));
  s.hif = R0(LogUni(rng, 4500, s.midf));
  s.hif_q = R1(Uni(rng, 0.7, 2));
  s.distortion_threshold = R2(Uni(rng, 0.4, 0.7));
}

void RandomizeCp(SBAudio::CpSettings &s, std::mt19937 &rng) {
  s.nvol = R2(Uni(rng, 0.6, 1.0));
  s.nattack = R0(Uni(rng, 5, 15));
  s.ndecay = R0(LogUni(rng, 60, 250));
  s.tone = R0(LogUni(rng, 800, 3000));
  s.fq = R1(Uni(rng, 1, 6));
  s.eg_attack = R0(Uni(rng, 5, 15));
  s.eg_decay = R0(LogUni(rng, 60, 300));
  s.eg_sustain = R2(Uni(rng, 0.2, 0.5));
  s.eg_release = R0(LogUni(rng, 80, 250));
  const int lfo_types[] = {usaw, usaw, sine, tri};
  s.lfo_type = lfo_types[std::uniform_int_distribution<int>(0, 3)(rng)];
  s.lfo_rate = R1(Uni(rng, 2, 10));

  // The extra claps: each later than the last, the spread is what makes it
  // sound like several hands. Voice 4 is the room tail.
  s.v2_delay_ms = R0(Uni(rng, 6, 15));
  s.v3_delay_ms = R0(s.v2_delay_ms + Uni(rng, 5, 12));
  s.v4_delay_ms = R0(s.v3_delay_ms + Uni(rng, 5, 15));
  s.v2_vol = R2(Uni(rng, 0.5, 0.8));
  s.v3_vol = R2(Uni(rng, 0.4, 0.7));
  s.v4_vol = R2(Uni(rng, 0.2, 0.6));
  s.v2_attack = R0(Uni(rng, 5, 15));
  s.v3_attack = R0(Uni(rng, 5, 15));
  s.v4_attack = R0(Uni(rng, 5, 15));
  s.v2_decay = R0(Uni(rng, 100, 200));
  s.v3_decay = R0(Uni(rng, 150, 300));
  s.v4_decay = R0(LogUni(rng, 250, 700));
  s.distortion_threshold = R2(Uni(rng, 0.3, 0.6));
}

void RandomizeFm(SBAudio::FmDrumSettings &s, std::mt19937 &rng) {
  // Three kinds: tom (low, near-harmonic), metal (higher, inharmonic,
  // short) and blip (mid, simple ratio, very short).
  const double r = Uni(rng, 0, 1);
  if (r < 0.4) {  // tom
    const double ratios[] = {1.0, 1.5, 2.0, 2.3, 3.0, 3.4};
    s.carrier_freq = R1(LogUni(rng, 55, 200));
    s.modulator_freq_ratio =
        ratios[std::uniform_int_distribution<int>(0, 5)(rng)];
    s.carrier_eg_decay = R0(LogUni(rng, 80, 300));
    s.modulator_amplitude = R2(Uni(rng, 0.2, 0.6));
  } else if (r < 0.75) {  // metal
    const double ratios[] = {1.41, 2.76, 3.5, 5.19, 7.03, 13.7};
    s.carrier_freq = R1(LogUni(rng, 150, 600));
    s.modulator_freq_ratio =
        ratios[std::uniform_int_distribution<int>(0, 5)(rng)];
    s.carrier_eg_decay = R0(LogUni(rng, 20, 150));
    s.modulator_amplitude = R2(Uni(rng, 0.5, 1.0));
  } else {  // blip
    const double ratios[] = {0.5, 1.0, 2.0, 3.0, 4.0};
    s.carrier_freq = R1(LogUni(rng, 200, 900));
    s.modulator_freq_ratio =
        ratios[std::uniform_int_distribution<int>(0, 4)(rng)];
    s.carrier_eg_decay = R0(LogUni(rng, 15, 80));
    s.modulator_amplitude = R2(Uni(rng, 0.3, 0.9));
  }
  s.carrier_eg_attack = R1(Uni(rng, 0.5, 5));
  s.carrier_eg_sustain = R2(Uni(rng, 0, 0.25));
  s.carrier_eg_release = R0(LogUni(rng, 10, 150));

  // Modulator envelope no slower than the carrier's: bright at the hit,
  // darker as it dies away.
  s.modulator_eg_attack = R1(Uni(rng, 0.5, s.carrier_eg_attack));
  s.modulator_eg_decay =
      R0(Uni(rng, s.carrier_eg_decay * 0.25, s.carrier_eg_decay));
  s.modulator_eg_sustain = R2(Uni(rng, 0, s.carrier_eg_sustain));
  s.modulator_eg_release =
      R0(Uni(rng, std::min(10.0, s.carrier_eg_release), s.carrier_eg_release));
}

void RandomizeLz(SBAudio::LazerSettings &s, std::mt19937 &rng) {
  s.freq = R0(LogUni(rng, 150, 900));
  s.osc_range = R0(Uni(rng, 12, 60));
  s.attack = R1(Uni(rng, 1, 15));
  s.decay = R0(LogUni(rng, 60, 400));
}

bool RandomizePart(SBAudio::DrumSettings &s, const std::string &part,
                   std::mt19937 &rng) {
  if (part == "bd") {
    RandomizeBd(s.bd, rng);
  } else if (part == "sd") {
    RandomizeSd(s.sd, rng);
  } else if (part == "hh") {
    RandomizeHat(s.hh, false, rng);
  } else if (part == "oh") {
    RandomizeHat(s.oh, true, rng);
  } else if (part == "cp") {
    RandomizeCp(s.cp, rng);
  } else if (part == "fm1") {
    RandomizeFm(s.fm1, rng);
  } else if (part == "fm2") {
    RandomizeFm(s.fm2, rng);
  } else if (part == "fm3") {
    RandomizeFm(s.fm3, rng);
  } else if (part == "lz") {
    RandomizeLz(s.lz, rng);
  } else {
    return false;
  }
  return true;
}

void RandomizeKit(SBAudio::DrumSettings &s, std::mt19937 &rng) {
  for (const auto &p : PartNames()) RandomizePart(s, p, rng);
  s.name = "-- random UNSAVED--";
}

}  // namespace drum_randomizer

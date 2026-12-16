// cppcheck-suppress-file syntaxError
#include <gtest/gtest.h>

#include <cmath>

#include "drum_synth_modules.h"

namespace {

// Peak |L| and |R| over ~1s after a hit (long enough for the v4 tail).
StereoVal HitPeak(SBAudio::HandClap &cp) {
  cp.NoteOn(1.0);
  StereoVal peak{0, 0};
  for (int i = 0; i < 44100; ++i) {
    StereoVal v = cp.Generate();
    peak.left = std::max(peak.left, std::abs(v.left));
    peak.right = std::max(peak.right, std::abs(v.right));
  }
  return peak;
}

}  // namespace

TEST(HandClap, MakesSound) {
  SBAudio::HandClap cp;
  cp.dca_.m_amplitude_control = 1.0;
  StereoVal p = HitPeak(cp);
  EXPECT_GT(p.left, 0.01);
}

// cp_vol 0 must silence every clap voice, including the v4 reverb tail,
// which skips the shared amp envelope.
TEST(HandClap, ZeroVolumeSilencesTail) {
  SBAudio::HandClap cp;
  cp.dca_.m_amplitude_control = 0.0;
  cp.voice4_vol_ = 1.0;
  StereoVal p = HitPeak(cp);
  EXPECT_EQ(p.left, 0.0);
  EXPECT_EQ(p.right, 0.0);
}

// Only the tail playing (other voices muted): hard right pan keeps it out
// of the left channel.
TEST(HandClap, TailFollowsPan) {
  SBAudio::HandClap cp;
  cp.dca_.m_amplitude_control = 1.0;
  cp.dca_.m_pan_control = 1.0;
  cp.voices_[0].noise->m_amplitude = 0.0;
  cp.voice2_vol_ = 0.0;
  cp.voice3_vol_ = 0.0;
  cp.voice4_vol_ = 1.0;
  StereoVal p = HitPeak(cp);
  EXPECT_GT(p.right, 0.01);
  EXPECT_LT(p.left, p.right * 0.01);
}

namespace {

struct Meas {
  double rms, zc_per_sec;
};

// Clap through all four voices with the given band-pass and LFO settings,
// as DrumSynth::Update() sets them.
Meas MeasureClap(double tone, double fq) {
  SBAudio::HandClap cp;
  cp.dca_.m_amplitude_control = 1.0;
  cp.SetVoiceSound(0.7, tone, fq, usaw, 4);
  cp.NoteOn(1.0);
  constexpr int kN = 22050;
  double sum = 0;
  int zc = 0;
  double prev = 0;
  for (int i = 0; i < kN; ++i) {
    double x = cp.Generate().left;
    sum += x * x;
    if ((x > 0) != (prev > 0)) ++zc;
    prev = x;
  }
  return {std::sqrt(sum / kN), zc * 44100.0 / kN};
}

}  // namespace

// cp_tone must change the clap's colour (it used to be buried under
// unfiltered noise, so every clap sounded the same).
TEST(HandClap, ToneChangesBrightness) {
  for (double fq : {1.2, 5.0}) {
    Meas dark = MeasureClap(900, fq);
    Meas bright = MeasureClap(2700, fq);
    EXPECT_GT(bright.zc_per_sec, dark.zc_per_sec * 1.7) << "fq " << fq;
  }
}

// cp_fq changes the colour, not mostly the volume.
TEST(HandClap, LevelSteadyAcrossQ) {
  double lo = 1e9, hi = 0;
  for (double fq : {1.0, 2.0, 3.0, 5.0, 7.0, 10.0}) {
    // Average a few hits: at high Q the resonant band-pass makes single
    // noise bursts vary.
    double rms = 0;
    for (int hit = 0; hit < 4; ++hit) rms += MeasureClap(1500, fq).rms / 4;
    lo = std::min(lo, rms);
    hi = std::max(hi, rms);
  }
  EXPECT_GT(lo, 0.03);
  EXPECT_LT(hi / lo, 1.8);  // within ~5 dB
}

TEST(HandClap, MakeupClampsOutOfRangeQ) {
  EXPECT_DOUBLE_EQ(SBAudio::ClapMakeupForQ(0.2), SBAudio::ClapMakeupForQ(1));
  EXPECT_DOUBLE_EQ(SBAudio::ClapMakeupForQ(50), SBAudio::ClapMakeupForQ(10));
  EXPECT_GT(SBAudio::ClapMakeupForQ(1), SBAudio::ClapMakeupForQ(5));
}

// cp_nvol / cp_tone / cp_fq / LFO used to reach only the first of the four
// clap voices.
TEST(HandClap, VoiceSoundReachesAllVoices) {
  SBAudio::HandClap cp;
  cp.SetVoiceSound(0.42, 2200, 2.5, tri, 9.5);
  for (const auto &v : cp.voices_) {
    EXPECT_DOUBLE_EQ(v.noise->m_amplitude, 0.42);
    EXPECT_DOUBLE_EQ(v.makeup, SBAudio::ClapMakeupForQ(2.5));
    EXPECT_DOUBLE_EQ(v.lfo->m_osc_fo, 9.5);
    EXPECT_EQ(v.lfo->m_waveform, tri);
  }
}

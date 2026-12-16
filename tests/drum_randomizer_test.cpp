// cppcheck-suppress-file syntaxError
#include "drum_randomizer.h"

#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <random>
#include <set>
#include <string>

using SBAudio::DrumSettings;

namespace {

constexpr int kRuns = 2000;

nlohmann::json ToJson(const DrumSettings &s) {
  return nlohmann::json(s);
}

}  // namespace

TEST(DrumRandomizer, PartNames) {
  EXPECT_EQ(drum_randomizer::PartNames().size(), 9u);
  EXPECT_TRUE(drum_randomizer::IsPart("bd"));
  EXPECT_TRUE(drum_randomizer::IsPart("fm3"));
  EXPECT_FALSE(drum_randomizer::IsPart("cp2"));
  EXPECT_FALSE(drum_randomizer::IsPart(""));
}

TEST(DrumRandomizer, UnknownPartChangesNothing) {
  std::mt19937 rng(1);
  DrumSettings s;
  auto before = ToJson(s);
  EXPECT_FALSE(drum_randomizer::RandomizePart(s, "kick", rng));
  EXPECT_EQ(ToJson(s), before);
}

// Re-rolling one part must leave every other part alone.
TEST(DrumRandomizer, PartOnlyTouchesThatPart) {
  for (const auto &part : drum_randomizer::PartNames()) {
    std::mt19937 rng(42);
    DrumSettings s;
    auto before = ToJson(s);
    ASSERT_TRUE(drum_randomizer::RandomizePart(s, part, rng));
    auto after = ToJson(s);
    for (auto it = before.begin(); it != before.end(); ++it) {
      if (it.key() == part) {
        EXPECT_NE(after[it.key()], it.value()) << part << " didn't change";
      } else {
        EXPECT_EQ(after[it.key()], it.value())
            << "rolling " << part << " changed " << it.key();
      }
    }
  }
}

TEST(DrumRandomizer, KeepsVolumePanAndDelay) {
  std::mt19937 rng(7);
  DrumSettings s;
  s.sd.vol = 0.33;
  s.sd.pan = -0.4;
  s.sd.use_delay = true;
  s.sd.delay_ms = 77;
  s.fm2.vol = 0.12;
  drum_randomizer::RandomizeKit(s, rng);
  EXPECT_DOUBLE_EQ(s.sd.vol, 0.33);
  EXPECT_DOUBLE_EQ(s.sd.pan, -0.4);
  EXPECT_TRUE(s.sd.use_delay);
  EXPECT_DOUBLE_EQ(s.sd.delay_ms, 77);
  EXPECT_DOUBLE_EQ(s.fm2.vol, 0.12);
  EXPECT_EQ(s.name, "-- random UNSAVED--");
}

TEST(DrumRandomizer, KickRules) {
  std::mt19937 rng(3);
  int chirps = 0;
  for (int i = 0; i < kRuns; ++i) {
    SBAudio::BdSettings b;
    drum_randomizer::RandomizeBd(b, rng);
    EXPECT_GE(b.frequency, 38);
    EXPECT_LE(b.frequency, 65);
    EXPECT_LE(b.attack, 3);
    EXPECT_GE(b.decay, 250);
    EXPECT_LE(b.decay, 1100);
    if (b.pitch_env2_range > 0) EXPECT_LE(b.pitch_env2_decay, b.decay);
    EXPECT_LT(b.mod_decay, b.decay);
    EXPECT_FALSE(b.hard_sync);
    if (b.chirp_enabled) ++chirps;
  }
  EXPECT_GT(chirps, kRuns / 10);
  EXPECT_LT(chirps, kRuns / 2);
}

TEST(DrumRandomizer, SnareRules) {
  std::mt19937 rng(4);
  for (int i = 0; i < kRuns; ++i) {
    SBAudio::SdSettings s;
    drum_randomizer::RandomizeSd(s, rng);
    EXPECT_GE(s.frequency, 140);
    EXPECT_LE(s.frequency, 260);
    EXPECT_EQ(s.hi_osc_waveform, NOISE);
    EXPECT_LE(s.pitch_eg_decay, s.decay);
    EXPECT_GE(s.noise_vol, 0.45);
  }
}

TEST(DrumRandomizer, HatRules) {
  std::mt19937 rng(5);
  for (int i = 0; i < kRuns; ++i) {
    SBAudio::HhSettings hh, oh;
    drum_randomizer::RandomizeHat(hh, false, rng);
    drum_randomizer::RandomizeHat(oh, true, rng);
    EXPECT_LE(hh.decay, 90);
    EXPECT_GE(oh.decay, 150);
    EXPECT_LE(hh.hif, hh.midf);
    EXPECT_LE(oh.hif, oh.midf);
    EXPECT_GE(hh.midf, 7000);
  }
}

TEST(DrumRandomizer, ClapVoicesSpreadInOrder) {
  std::mt19937 rng(6);
  for (int i = 0; i < kRuns; ++i) {
    SBAudio::CpSettings c;
    drum_randomizer::RandomizeCp(c, rng);
    EXPECT_LT(c.v2_delay_ms, c.v3_delay_ms);
    EXPECT_LT(c.v3_delay_ms, c.v4_delay_ms);
    EXPECT_GE(c.tone, 800);
    EXPECT_LE(c.tone, 3000);
  }
}

TEST(DrumRandomizer, FmModulatorNoSlowerThanCarrier) {
  std::mt19937 rng(8);
  std::set<double> freqs;
  for (int i = 0; i < kRuns; ++i) {
    SBAudio::FmDrumSettings f;
    drum_randomizer::RandomizeFm(f, rng);
    EXPECT_LE(f.modulator_eg_attack, f.carrier_eg_attack);
    EXPECT_LE(f.modulator_eg_decay, f.carrier_eg_decay);
    EXPECT_LE(f.modulator_eg_sustain, f.carrier_eg_sustain);
    EXPECT_LE(f.modulator_eg_release, f.carrier_eg_release);
    EXPECT_LE(f.modulator_amplitude, 1.0);
    EXPECT_GE(f.carrier_freq, 55);
    EXPECT_LE(f.carrier_freq, 900);
    freqs.insert(f.carrier_freq);
  }
  EXPECT_GT(freqs.size(), 100u);
}

TEST(DrumRandomizer, LazerRanges) {
  std::mt19937 rng(9);
  for (int i = 0; i < kRuns; ++i) {
    SBAudio::LazerSettings l;
    drum_randomizer::RandomizeLz(l, rng);
    EXPECT_GE(l.freq, 150);
    EXPECT_LE(l.freq, 900);
    EXPECT_LE(l.decay, 400);
  }
}

TEST(DrumRandomizer, SameSeedSameKit) {
  std::mt19937 a(99), b(99);
  DrumSettings s1, s2;
  drum_randomizer::RandomizeKit(s1, a);
  drum_randomizer::RandomizeKit(s2, b);
  EXPECT_EQ(ToJson(s1), ToJson(s2));
}

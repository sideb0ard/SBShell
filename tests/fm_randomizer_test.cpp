// cppcheck-suppress-file syntaxError
#include "fm_randomizer.h"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <set>
#include <string>

namespace {

struct OpView {
  unsigned int wav;
  double ratio, detune, att, dec, sus, rel, out;
  unsigned int lfo_dest;
};

std::array<OpView, 4> View(const SBAudio::fmsynthsettings &s) {
  return {{
      {s.m_op1_waveform, s.m_op1_ratio, s.m_op1_detune_cents, s.m_eg1_attack_ms,
       s.m_eg1_decay_ms, s.m_eg1_sustain_lvl, s.m_eg1_release_ms,
       s.m_op1_output_lvl, s.m_lfo1_mod_dest1},
      {s.m_op2_waveform, s.m_op2_ratio, s.m_op2_detune_cents, s.m_eg2_attack_ms,
       s.m_eg2_decay_ms, s.m_eg2_sustain_lvl, s.m_eg2_release_ms,
       s.m_op2_output_lvl, s.m_lfo1_mod_dest2},
      {s.m_op3_waveform, s.m_op3_ratio, s.m_op3_detune_cents, s.m_eg3_attack_ms,
       s.m_eg3_decay_ms, s.m_eg3_sustain_lvl, s.m_eg3_release_ms,
       s.m_op3_output_lvl, s.m_lfo1_mod_dest3},
      {s.m_op4_waveform, s.m_op4_ratio, s.m_op4_detune_cents, s.m_eg4_attack_ms,
       s.m_eg4_decay_ms, s.m_eg4_sustain_lvl, s.m_eg4_release_ms,
       s.m_op4_output_lvl, s.m_lfo1_mod_dest4},
  }};
}

bool InRatioTable(double r) {
  for (double t : SBAudio::GetDxRatios())
    if (std::abs(t - r) < 1e-9) return true;
  return false;
}

constexpr int kPatches = 5000;

}  // namespace

TEST(FmRandomizerTest, CarrierTable) {
  // op1 is heard in every algorithm
  for (unsigned a = 0; a < 8; a++) EXPECT_TRUE(fm_randomizer::IsCarrier(a, 1));
  EXPECT_FALSE(fm_randomizer::IsCarrier(0, 2));
  EXPECT_TRUE(fm_randomizer::IsCarrier(4, 3));
  EXPECT_FALSE(fm_randomizer::IsCarrier(4, 4));
  EXPECT_TRUE(fm_randomizer::IsCarrier(5, 2));
  EXPECT_FALSE(fm_randomizer::IsCarrier(5, 4));
  for (int op = 1; op <= 4; op++) EXPECT_TRUE(fm_randomizer::IsCarrier(7, op));
  EXPECT_FALSE(fm_randomizer::IsCarrier(8, 1));
  EXPECT_FALSE(fm_randomizer::IsCarrier(0, 5));
}

TEST(FmRandomizerTest, EveryPatchFollowsTheRules) {
  std::mt19937 rng(1234);
  for (int n = 0; n < kPatches; n++) {
    SBAudio::fmsynthsettings s{};
    auto character = fm_randomizer::Randomize(s, rng);
    const auto ops = View(s);
    const auto &lead = ops[0];
    const std::string where = "patch " + std::to_string(n) + " algo " +
                              std::to_string(s.m_voice_mode) + " " +
                              fm_randomizer::CharacterName(character);
    ASSERT_LT(s.m_voice_mode, 8u) << where;

    // Main carrier plays the note, loud
    EXPECT_EQ(lead.ratio, 1.0) << where;
    EXPECT_GE(lead.out, 92) << where;

    for (int i = 0; i < 4; i++) {
      const auto &op = ops[i];
      const std::string at = where + " op" + std::to_string(i + 1);
      // Valid for the setters, and never noise
      EXPECT_TRUE(InRatioTable(op.ratio)) << at << " ratio " << op.ratio;
      EXPECT_GE(op.att, 1) << at;
      EXPECT_LE(op.att, 5000) << at;
      EXPECT_GE(op.dec, 1) << at;
      EXPECT_LE(op.dec, 5000) << at;
      EXPECT_GE(op.rel, 1) << at;
      EXPECT_LE(op.rel, 5000) << at;
      EXPECT_GE(op.sus, 0) << at;
      EXPECT_LE(op.sus, 1) << at;
      EXPECT_LE(op.out, 99) << at;
      EXPECT_LE(std::abs(op.detune), 7) << at;
      EXPECT_NE(op.wav, static_cast<unsigned>(NOISE)) << at;
      EXPECT_NE(op.wav, static_cast<unsigned>(PNOISE)) << at;

      if (fm_randomizer::IsCarrier(s.m_voice_mode, i + 1)) {
        EXPECT_GE(op.out, 82) << at;
      } else {
        // Modulators: audible, and never slower than the main carrier
        EXPECT_GE(op.out, 55) << at;
        EXPECT_LE(op.att, lead.att) << at;
        EXPECT_LE(op.dec, std::max(1.0, lead.dec)) << at;
        EXPECT_LE(op.sus, lead.sus) << at;
        EXPECT_LE(op.rel, std::max(1.0, lead.rel)) << at;
      }
    }

    // Vibrato is all operators or none, and gentle
    int vibrato_ops = 0;
    for (const auto &op : ops)
      vibrato_ops += op.lfo_dest == DX_LFO_DEST_VIBRATO;
    EXPECT_TRUE(vibrato_ops == 0 || vibrato_ops == 4) << where;
    if (vibrato_ops == 4) {
      EXPECT_LE(s.m_lfo1_intensity, 0.15) << where;
      EXPECT_NE(character, fm_randomizer::Character::kBass) << where;
    }

    EXPECT_GE(s.m_op4_feedback, 0) << where;
    EXPECT_LE(s.m_op4_feedback, 35) << where;
    EXPECT_LE(s.m_portamento_time_ms, 150) << where;
    EXPECT_TRUE(s.m_pitchbend_range == 2 || s.m_pitchbend_range == 12);
    EXPECT_GE(s.m_lfo1_rate, 0.02) << where;
    EXPECT_LE(s.m_lfo1_rate, 20) << where;
    EXPECT_GE(s.m_lfo1_intensity, 0) << where;
    EXPECT_LE(s.m_lfo1_intensity, 1) << where;
    EXPECT_NE(std::string(s.m_settings_name)
                  .find(fm_randomizer::CharacterName(character)),
              std::string::npos);
  }
}

TEST(FmRandomizerTest, CoversAllAlgorithmsAndCharacters) {
  std::mt19937 rng(99);
  std::set<unsigned> algos;
  std::set<std::string> characters;
  for (int n = 0; n < 2000; n++) {
    SBAudio::fmsynthsettings s{};
    characters.insert(
        fm_randomizer::CharacterName(fm_randomizer::Randomize(s, rng)));
    algos.insert(s.m_voice_mode);
  }
  EXPECT_EQ(algos.size(), 8u);
  EXPECT_EQ(characters.size(), 5u);
}

TEST(FmRandomizerTest, SometimesUsesVibrato) {
  std::mt19937 rng(5);
  int with_vibrato = 0;
  for (int n = 0; n < 1000; n++) {
    SBAudio::fmsynthsettings s{};
    fm_randomizer::Randomize(s, rng);
    with_vibrato += s.m_lfo1_mod_dest1 == DX_LFO_DEST_VIBRATO;
  }
  EXPECT_GT(with_vibrato, 50);
  EXPECT_LT(with_vibrato, 300);
}

TEST(FmRandomizerTest, SameSeedSamePatch) {
  std::mt19937 a(7), b(7);
  SBAudio::fmsynthsettings s1{}, s2{};
  fm_randomizer::Randomize(s1, a);
  fm_randomizer::Randomize(s2, b);
  EXPECT_EQ(s1.m_voice_mode, s2.m_voice_mode);
  EXPECT_EQ(s1.m_op2_ratio, s2.m_op2_ratio);
  EXPECT_EQ(s1.m_eg3_attack_ms, s2.m_eg3_attack_ms);
  EXPECT_EQ(std::string(s1.m_settings_name), std::string(s2.m_settings_name));
}

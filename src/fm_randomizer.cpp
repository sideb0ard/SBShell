#include "fm_randomizer.h"

#include <fmsynth_voice.h>

#include <algorithm>
#include <array>
#include <cstdio>

namespace fm_randomizer {

namespace {

// Bit (op - 1) set = that operator is a carrier, per algorithm 0-7. Matches
// the routing in FMSynthVoice::DoVoice.
constexpr unsigned kCarrierMask[8] = {
    0b0001,  // 0: 4 -> 3 -> 2 -> 1
    0b0001,  // 1: (3 + 4) -> 2 -> 1
    0b0001,  // 2: 3 -> 2 -> 1, 4 -> 1
    0b0001,  // 3: 4 -> 3 -> 1, 2 -> 1
    0b0101,  // 4: 2 -> 1, 4 -> 3
    0b0111,  // 5: 4 -> 1, 2, 3
    0b0111,  // 6: 4 -> 3, 1 and 2 alone
    0b1111,  // 7: all four, additive
};

// Pointers to one operator's fields in fmsynthsettings.
struct Op {
  unsigned int *wav;
  double *ratio, *detune, *att, *dec, *sus, *rel, *out;
  unsigned int *lfo_dest;
};

std::array<Op, 4> Ops(SBAudio::fmsynthsettings &s) {
  return {{
      {&s.m_op1_waveform, &s.m_op1_ratio, &s.m_op1_detune_cents,
       &s.m_eg1_attack_ms, &s.m_eg1_decay_ms, &s.m_eg1_sustain_lvl,
       &s.m_eg1_release_ms, &s.m_op1_output_lvl, &s.m_lfo1_mod_dest1},
      {&s.m_op2_waveform, &s.m_op2_ratio, &s.m_op2_detune_cents,
       &s.m_eg2_attack_ms, &s.m_eg2_decay_ms, &s.m_eg2_sustain_lvl,
       &s.m_eg2_release_ms, &s.m_op2_output_lvl, &s.m_lfo1_mod_dest2},
      {&s.m_op3_waveform, &s.m_op3_ratio, &s.m_op3_detune_cents,
       &s.m_eg3_attack_ms, &s.m_eg3_decay_ms, &s.m_eg3_sustain_lvl,
       &s.m_eg3_release_ms, &s.m_op3_output_lvl, &s.m_lfo1_mod_dest3},
      {&s.m_op4_waveform, &s.m_op4_ratio, &s.m_op4_detune_cents,
       &s.m_eg4_attack_ms, &s.m_eg4_decay_ms, &s.m_eg4_sustain_lvl,
       &s.m_eg4_release_ms, &s.m_op4_output_lvl, &s.m_lfo1_mod_dest4},
  }};
}

// Carrier envelope ranges and modulation depth for each character.
struct Shape {
  double att_lo, att_hi, dec_lo, dec_hi, sus_lo, sus_hi, rel_lo, rel_hi;
  double mod_lo, mod_hi;  // modulator output level range
};

Shape ShapeFor(Character c) {
  switch (c) {
    case Character::kPluck:
      return {1, 8, 120, 600, 0.0, 0.25, 60, 300, 76, 90};
    case Character::kKeys:
      return {1, 20, 400, 1500, 0.3, 0.7, 150, 600, 72, 88};
    case Character::kPad:
      return {200, 1500, 800, 3000, 0.6, 1.0, 600, 2500, 62, 82};
    case Character::kBass:
      return {1, 10, 200, 900, 0.4, 0.9, 40, 200, 74, 90};
    case Character::kBell:
    default:
      return {1, 5, 800, 3000, 0.0, 0.2, 400, 2000, 70, 86};
  }
}

double Uni(std::mt19937 &rng, double lo, double hi) {
  return std::uniform_real_distribution<double>(lo, hi)(rng);
}

bool Chance(std::mt19937 &rng, double p) {
  return Uni(rng, 0.0, 1.0) < p;
}

template <size_t N>
double Pick(std::mt19937 &rng, const double (&vals)[N]) {
  return vals[std::uniform_int_distribution<size_t>(0, N - 1)(rng)];
}

// Weighted pick of an index: weights need not sum to anything in particular.
template <size_t N>
size_t PickWeighted(std::mt19937 &rng, const double (&weights)[N]) {
  double total = 0;
  for (double w : weights) total += w;
  double r = Uni(rng, 0.0, total);
  for (size_t i = 0; i < N; i++) {
    if (r < weights[i]) return i;
    r -= weights[i];
  }
  return N - 1;
}

unsigned int CarrierWave(std::mt19937 &rng, Character c) {
  // sine, tri, saw, square
  const double bass[] = {85, 10, 5, 0};
  const double other[] = {70, 15, 10, 5};
  static const unsigned int kWaves[] = {SINE, TRI, SAW1, SQUARE};
  return kWaves[PickWeighted(rng, c == Character::kBass ? bass : other)];
}

unsigned int ModulatorWave(std::mt19937 &rng) {
  const double weights[] = {80, 8, 7, 5};
  static const unsigned int kWaves[] = {SINE, TRI, SAW1, SQUARE};
  return kWaves[PickWeighted(rng, weights)];
}

// All from the dx_ratios table, so ratioz() / presets show the same values.
constexpr double kHarmonic[] = {1, 2, 2, 3, 3, 4, 5, 6, 7, 8};
constexpr double kBassMod[] = {1, 1, 2, 2, 3};
constexpr double kInharmonic[] = {1.41, 1.73, 2.82, 3.14,
                                  3.46, 4.24, 5.19, 7.07};

double ModulatorRatio(std::mt19937 &rng, Character c) {
  switch (c) {
    case Character::kBass:
      return Pick(rng, kBassMod);
    case Character::kBell:
      return Pick(rng, kInharmonic);
    default:
      return Chance(rng, 0.15) ? Pick(rng, kInharmonic) : Pick(rng, kHarmonic);
  }
}

double ExtraCarrierRatio(std::mt19937 &rng, Character c) {
  constexpr double kBass[] = {0.5, 1};
  constexpr double kBright[] = {1, 2, 3, 4};
  constexpr double kWarm[] = {0.5, 1, 1, 2, 2, 3, 4};
  switch (c) {
    case Character::kBass:
      return Pick(rng, kBass);
    case Character::kPluck:
    case Character::kBell:
      return Pick(rng, kBright);
    default:
      return Pick(rng, kWarm);
  }
}

}  // namespace

const char *CharacterName(Character c) {
  switch (c) {
    case Character::kPluck:
      return "pluck";
    case Character::kKeys:
      return "keys";
    case Character::kPad:
      return "pad";
    case Character::kBass:
      return "bass";
    case Character::kBell:
      return "bell";
  }
  return "?";
}

bool IsCarrier(unsigned int algo, int op) {
  if (algo >= 8 || op < 1 || op > 4) return false;
  return (kCarrierMask[algo] >> (op - 1)) & 1u;
}

Character Randomize(SBAudio::fmsynthsettings &s, std::mt19937 &rng) {
  const unsigned int algo = std::uniform_int_distribution<unsigned>(0, 7)(rng);
  const bool has_modulators = kCarrierMask[algo] != 0b1111;

  const double char_weights[] = {25, 25, 20, 15, 15};
  auto character = static_cast<Character>(PickWeighted(rng, char_weights));
  // A bell is all modulation: with no modulators it's just a soft sine
  if (character == Character::kBell && !has_modulators)
    character = Character::kKeys;
  const Shape shape = ShapeFor(character);

  snprintf(s.m_settings_name, sizeof(s.m_settings_name),
           "-- random %s UNSAVED--", CharacterName(character));
  s.m_voice_mode = algo;

  auto ops = Ops(s);

  // Carriers first: op1 is the main one, and the modulators follow its
  // envelope.
  int carrier_num = 0;
  for (int i = 0; i < 4; i++) {
    if (!IsCarrier(algo, i + 1)) continue;
    Op &op = ops[i];
    const bool main = (i == 0);
    *op.wav = CarrierWave(rng, character);
    *op.ratio = main ? 1.0 : ExtraCarrierRatio(rng, character);
    // Main carrier nearly in tune; the others spread to alternate sides
    *op.detune =
        main ? Uni(rng, -2, 2) : (carrier_num % 2 ? -1 : 1) * Uni(rng, 1, 7);
    *op.att = Uni(rng, shape.att_lo, shape.att_hi);
    *op.dec = Uni(rng, shape.dec_lo, shape.dec_hi);
    *op.sus = Uni(rng, shape.sus_lo, shape.sus_hi);
    *op.rel = Uni(rng, shape.rel_lo, shape.rel_hi);
    *op.out = main ? Uni(rng, 92, 99) : Uni(rng, 82, 95);
    carrier_num++;
  }

  const Op &lead = ops[0];
  for (int i = 0; i < 4; i++) {
    if (IsCarrier(algo, i + 1)) continue;
    Op &op = ops[i];
    *op.wav = ModulatorWave(rng);
    *op.ratio = ModulatorRatio(rng, character);
    *op.detune = Uni(rng, -3, 3);
    // Never slower than the main carrier: brightness comes in with the note
    // and has faded by the time the note does.
    *op.att = std::clamp(*lead.att * Uni(rng, 0.2, 1.0), 1.0, *lead.att);
    *op.dec = std::max(1.0, *lead.dec * Uni(rng, 0.3, 1.0));
    *op.sus = *lead.sus * Uni(rng, 0.3, 1.0);
    *op.rel = std::max(1.0, *lead.rel * Uni(rng, 0.3, 1.0));
    // High ratios get harsh fast, so they get less depth
    double depth = Uni(rng, shape.mod_lo, shape.mod_hi);
    if (*op.ratio > 4) depth -= 5;
    if (*op.ratio > 7) depth -= 5;
    *op.out = std::max(55.0, depth);
  }

  // op4 self-feedback: grit. Lighter when op4 is heard directly.
  if (Chance(rng, 0.5))
    s.m_op4_feedback = 0;
  else
    s.m_op4_feedback = Uni(rng, 5, IsCarrier(algo, 4) ? 20 : 35);

  // Voice
  const bool bass = character == Character::kBass;
  s.m_portamento_time_ms =
      Chance(rng, bass ? 0.5 : 0.2) ? Uni(rng, 15, 150) : 0.0;
  s.m_pitchbend_range = Chance(rng, 0.5) ? 2 : 12;
  s.m_legato_mode = Chance(rng, bass ? 0.5 : 0.1);
  switch (character) {
    case Character::kPad:
      s.m_reset_to_zero = false;
      break;
    case Character::kKeys:
      s.m_reset_to_zero = Chance(rng, 0.5);
      break;
    default:  // percussive: same attack on every note
      s.m_reset_to_zero = true;
  }
  s.m_note_number_to_decay_scaling =
      (character == Character::kPluck || character == Character::kKeys ||
       character == Character::kBell) &&
      Chance(rng, 0.5);

  // LFO: off, a slow timbre wobble (amp-mod on the modulators), tremolo
  // (amp-mod on the carriers), or vibrato. Vibrato goes on every operator
  // so their ratios stay locked and the whole note bends together; depth
  // is intensity x 2 semitones, so 0.04-0.15 is a gentle +/-0.1-0.3.
  const double lfo_weights[] = {40, has_modulators ? 30.0 : 0.0, 15,
                                character == Character::kBass ? 0.0 : 15.0};
  const size_t lfo_mode = PickWeighted(rng, lfo_weights);
  s.m_lfo1_waveform = Chance(rng, 0.7) ? sine : tri;
  for (int i = 0; i < 4; i++) {
    const bool carrier = IsCarrier(algo, i + 1);
    unsigned int dest = DX_LFO_DEST_NONE;
    if ((lfo_mode == 1 && !carrier) || (lfo_mode == 2 && carrier))
      dest = DX_LFO_DEST_AMP_MOD;
    else if (lfo_mode == 3)
      dest = DX_LFO_DEST_VIBRATO;
    *ops[i].lfo_dest = dest;
  }
  if (lfo_mode == 1) {
    s.m_lfo1_rate = Uni(rng, 0.1, 2.0);
    s.m_lfo1_intensity = Uni(rng, 0.1, 0.5);
  } else if (lfo_mode == 2) {
    s.m_lfo1_rate = Uni(rng, 3.0, 7.0);
    s.m_lfo1_intensity = Uni(rng, 0.1, 0.35);
  } else if (lfo_mode == 3) {
    s.m_lfo1_waveform = sine;
    s.m_lfo1_rate = Uni(rng, 4.5, 6.5);
    s.m_lfo1_intensity = Uni(rng, 0.04, 0.15);
  } else {
    s.m_lfo1_rate = 0.5;
    s.m_lfo1_intensity = 0.2;
  }

  return character;
}

}  // namespace fm_randomizer

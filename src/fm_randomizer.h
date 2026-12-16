#pragma once

#include <fmsynth.h>

#include <random>

// rand(fm): builds a random FM patch that follows some basic FM sound-design
// rules, instead of rolling every parameter independently.
//
// Patch character: first picks a type (pluck, keys, pad, bass or bell),
// which sets the envelope ranges and how much modulation there is.
//
// Carriers (the operators you hear, by algorithm) carry the pitch and the
// loudness:
//  - op1 is a carrier in every algorithm and always plays the note
//    (ratio 1.0), so the patch is in tune and has a solid fundamental.
//  - other carriers sit on simple octaves/harmonics (0.5, 1, 2, 3, 4), with
//    small opposite detunes for width.
//  - output levels are high (80-99): a quiet carrier is wasted.
//
// Modulators shape the timbre over the course of the note:
//  - envelope is never slower than the main carrier's: attack, decay and
//    release are each no longer than op1's, and sustain no higher. So the
//    brightness arrives with the note and fades before the note does, like
//    a real instrument, and never shows up after the note has ended.
//  - ratios are mostly whole numbers (harmonic tones); bells and a few
//    others get inharmonic ratios for metallic tones.
//  - output level (modulation depth) is 55-92, so modulators are always
//    audible, and is trimmed for high ratios, which get harsh quickly.
//  - mostly sine waves; never noise.
//
// Voice: portamento mostly off (short glides when on), op4 feedback mostly
// light, and the LFO is off, a slow timbre wobble on the modulators,
// tremolo on the carriers, or gentle vibrato on every operator (never on
// basses).
namespace fm_randomizer {

enum class Character { kPluck, kKeys, kPad, kBass, kBell };
const char *CharacterName(Character c);

// True if op (1-4) is a carrier, i.e. heard directly, in algorithm `algo`
// (the fmsynth voice mode, 0-7).
bool IsCarrier(unsigned int algo, int op);

// Fills every sound parameter in s (and its name) with a random patch.
// Leaves op1-3 feedback, the sustain overrides and velocity-to-attack alone.
// No allocation, so it's safe on the audio thread.
Character Randomize(SBAudio::fmsynthsettings &s, std::mt19937 &rng);

}  // namespace fm_randomizer

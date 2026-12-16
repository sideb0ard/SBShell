#pragma once

#include <drum_synth.h>

#include <random>
#include <string>
#include <vector>

// rand(drums) / rand(drums, "part"): random drum sounds that stay usable.
//
// Every part is rolled inside ranges taken from what works for that kind of
// drum, rather than over each parameter's full range:
//  - pitches sit where the drum lives (kick 38-65 Hz, snare body 140-260 Hz,
//    hats above 7 kHz, clap noise around 1-3 kHz).
//  - fast attacks; decays that suit the part (short closed hat, long open
//    hat, etc).
//  - envelopes that shape brightness (FM modulator, kick pitch sweep, snare
//    pitch EG) are shorter than the amp envelope, so a hit starts bright and
//    darkens as it fades.
//  - optional colour (kick chirp/noise/FM/distortion) is switched on only
//    some of the time.
//
// Volume, pan and the per-part delay settings are kept as they are, so the
// kit's balance and any effects you've set survive a re-roll.
namespace drum_randomizer {

// The part names rand() accepts, in display order.
const std::vector<std::string> &PartNames();
bool IsPart(const std::string &part);

void RandomizeBd(SBAudio::BdSettings &s, std::mt19937 &rng);
void RandomizeSd(SBAudio::SdSettings &s, std::mt19937 &rng);
// open=false: closed hat (short), open=true: open hat (long).
void RandomizeHat(SBAudio::HhSettings &s, bool open, std::mt19937 &rng);
void RandomizeCp(SBAudio::CpSettings &s, std::mt19937 &rng);
void RandomizeFm(SBAudio::FmDrumSettings &s, std::mt19937 &rng);
void RandomizeLz(SBAudio::LazerSettings &s, std::mt19937 &rng);

// Randomizes one part ("bd","sd","hh","oh","cp","fm1","fm2","fm3","lz").
// Returns false (and changes nothing) for an unknown part.
bool RandomizePart(SBAudio::DrumSettings &s, const std::string &part,
                   std::mt19937 &rng);

// Randomizes every part, and renames the kit so it isn't mistaken for a
// saved preset.
void RandomizeKit(SBAudio::DrumSettings &s, std::mt19937 &rng);

}  // namespace drum_randomizer

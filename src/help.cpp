#include "help.h"

#include <sstream>

#include "defjams.h"
#include "help_commands.h"
#include "interpreter/sound_cmds.hpp"

// clang-format off

// ─── topic sections ──────────────────────────────────────────────────────────

static std::string help_functions() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nARRAY / COLLECTION\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  len(arr|str|map)      " << COOL_COLOR_ORANGE << "- Returns length/size\n";
  ss << ANSI_COLOR_WHITE << "  head(arr)             " << COOL_COLOR_ORANGE << "- First element\n";
  ss << ANSI_COLOR_WHITE << "  tail(arr)             " << COOL_COLOR_ORANGE << "- All but first element\n";
  ss << ANSI_COLOR_WHITE << "  last(arr)             " << COOL_COLOR_ORANGE << "- Last element\n";
  ss << ANSI_COLOR_WHITE << "  push(arr, item)       " << COOL_COLOR_ORANGE << "- Append item\n";
  ss << ANSI_COLOR_WHITE << "  take_n(arr, n)        " << COOL_COLOR_ORANGE << "- First n elements\n";
  ss << ANSI_COLOR_WHITE << "  take_random_n(arr, n) " << COOL_COLOR_ORANGE << "- n random unique elements\n";
  ss << ANSI_COLOR_WHITE << "  reverse(arr)          " << COOL_COLOR_ORANGE << "- Reverse order\n";
  ss << ANSI_COLOR_WHITE << "  rotate(arr, n)        " << COOL_COLOR_ORANGE << "- Rotate by n positions\n";
  ss << ANSI_COLOR_WHITE << "  sort(arr)             " << COOL_COLOR_ORANGE << "- Sort ascending\n";
  ss << ANSI_COLOR_WHITE << "  shuffle(arr)          " << COOL_COLOR_ORANGE << "- Random shuffle\n";
  ss << ANSI_COLOR_WHITE << "  scramble(arr)         " << COOL_COLOR_ORANGE << "- Scramble 16-step rhythm (keeps active beats)\n";
  ss << ANSI_COLOR_WHITE << "  stutter(arr)          " << COOL_COLOR_ORANGE << "- Stutter effect on step pattern\n";
  ss << ANSI_COLOR_WHITE << "  invert(arr)           " << COOL_COLOR_ORANGE << "- Invert 0s and 1s (for rhythms)\n";
  ss << ANSI_COLOR_WHITE << "  is_array(val)         " << COOL_COLOR_ORANGE << "- True if value is an array\n";
  ss << ANSI_COLOR_WHITE << "  is_in(arr, item)      " << COOL_COLOR_ORANGE << "- True if item found\n";
  ss << ANSI_COLOR_WHITE << "  keys(map)             " << COOL_COLOR_ORANGE << "- Array of all map keys\n";
  ss << ANSI_COLOR_WHITE << "  bits(num)             " << COOL_COLOR_ORANGE << "- Integer to array of bits\n";
  ss << ANSI_COLOR_WHITE << "  hex(num)              " << COOL_COLOR_ORANGE << "- Integer to hex string\n\n";

  ss << COOL_COLOR_GREEN << "MATH\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  floor(num)                           " << COOL_COLOR_ORANGE << "- Largest integer <= num\n";
  ss << ANSI_COLOR_WHITE << "  abs(num)                             " << COOL_COLOR_ORANGE << "- Absolute value\n";
  ss << ANSI_COLOR_WHITE << "  log2(num)                            " << COOL_COLOR_ORANGE << "- log2\n";
  ss << ANSI_COLOR_WHITE << "  pow(base, exp)                       " << COOL_COLOR_ORANGE << "- base raised to exp\n";
  ss << ANSI_COLOR_WHITE << "  sin(num), cos(num)                   " << COOL_COLOR_ORANGE << "- Trig (radians)\n";
  ss << ANSI_COLOR_WHITE << "  max(a, b), min(a, b)                 " << COOL_COLOR_ORANGE << "- Larger/smaller value\n";
  ss << ANSI_COLOR_WHITE << "  incr(num, min, max)                  " << COOL_COLOR_ORANGE << "- Increment with wrap\n";
  ss << ANSI_COLOR_WHITE << "  rincr(num, min, max)                 " << COOL_COLOR_ORANGE << "- Decrement with wrap\n";
  ss << ANSI_COLOR_WHITE << "  dincr(num, min, max)                 " << COOL_COLOR_ORANGE << "- Drunk walk (+1 or -1)\n";
  ss << ANSI_COLOR_WHITE << "  scale(val, in_min, in_max, out_min, out_max) " << COOL_COLOR_ORANGE << "- Map range\n\n";

  ss << COOL_COLOR_GREEN << "RANDOM / GENERATIVE\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  rand(n)                        " << COOL_COLOR_ORANGE << "- Random 0..n-1 (rand() / rand(1): float 0-1); rand(arr) picks element\n";
  ss << ANSI_COLOR_WHITE << "  rand_array(size, min, max)     " << COOL_COLOR_ORANGE << "- Array of random numbers\n";
  ss << ANSI_COLOR_WHITE << "  rand_sixteenthz(n)             " << COOL_COLOR_ORANGE << "- n random unique 16th-note positions\n";
  ss << ANSI_COLOR_WHITE << "  rand_steps(len, hits)          " << COOL_COLOR_ORANGE << "- len-step 0/1 array with hits random 1s\n";
  ss << ANSI_COLOR_WHITE << "  perlin(x)                      " << COOL_COLOR_ORANGE << "- Perlin noise (smooth random)\n";
  ss << ANSI_COLOR_WHITE << "  bjork(pulses, steps)           " << COOL_COLOR_ORANGE << "- Euclidean rhythm pattern\n";
  ss << ANSI_COLOR_WHITE << "  gen_perc()                     " << COOL_COLOR_ORANGE << "- Load 8 random perc samples as prc0..prc7 + array percz\n";
  ss << ANSI_COLOR_WHITE << "  lsys_expand(axiom, rules, gen) " << COOL_COLOR_ORANGE << "- L-system sequence (gen 3-4 typical, max 6)\n";
  ss << ANSI_COLOR_WHITE << "    axiom=[0]  rules=[[0,2,4],[1,3,0],[2,4,1],[3,0,2],[4,1,3]]\n";
  ss << ANSI_COLOR_WHITE << "    let seq = lsys_expand([0], rules, 3)  " << COOL_COLOR_ORANGE << "-> 27-note index array\n";
  ss << ANSI_COLOR_WHITE << "    note_on_at(dx, notes[seq[i%len(seq)]], i*pp, dur=180) " << COOL_COLOR_ORANGE << "- use in run()\n\n";

  ss << COOL_COLOR_GREEN << "MUSIC THEORY\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  midi_ref()                            " << COOL_COLOR_ORANGE << "- Note names to MIDI numbers\n";
  ss << ANSI_COLOR_WHITE << "  notes_in_key(root, scale)             " << COOL_COLOR_ORANGE << "- MIDI notes in key/scale\n";
  ss << ANSI_COLOR_WHITE << "  print_keys(scale=0)                   " << COOL_COLOR_ORANGE << "- Notes of all 12 keys; scale 0=maj 1=nat min 2=harm min 3=mel min 4=phryg\n";
  ss << ANSI_COLOR_WHITE << "  notes_in_chord(root, key, mod, scale) " << COOL_COLOR_ORANGE << "- Key-aware chord (quality from scale)\n";
  ss << ANSI_COLOR_WHITE << "    mod:   0=triad 1=seventh 2=seventh_inv 3=root_inv 4=power 5=ninth\n";
  ss << ANSI_COLOR_WHITE << "    scale: 0=major 1=nat_minor 2=harm_minor 3=mel_minor 4=phrygian\n";
  ss << ANSI_COLOR_WHITE << "  chord_notes(root, type, mod)          " << COOL_COLOR_ORANGE << "- Key-independent chord\n";
  ss << ANSI_COLOR_WHITE << "    type: 0=major 1=minor 2=dim 3=power 4=sus2 5=sus4\n";
  ss << ANSI_COLOR_WHITE << "    mod:  0=triad 1=min7 2=maj7 3=inv_min7 4=inv_maj7\n";
  ss << ANSI_COLOR_WHITE << "  scale_note(note, key, scale)          " << COOL_COLOR_ORANGE << "- Quantize note to scale\n";
  ss << ANSI_COLOR_WHITE << "  scale_melody(notes, root, scale)      " << COOL_COLOR_ORANGE << "- Quantize melody array\n";
  ss << ANSI_COLOR_WHITE << "  algoz()                               " << COOL_COLOR_ORANGE << "- ASCII diagram of DX algorithms\n";
  ss << ANSI_COLOR_WHITE << "  ratioz()                              " << COOL_COLOR_ORANGE << "- Array of the DX operator ratios\n\n";

  ss << COOL_COLOR_GREEN << "SOUND GENERATOR CONTROL\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  note_on(gen, note, vel)                 " << COOL_COLOR_ORANGE << "- Trigger note\n";
  ss << ANSI_COLOR_WHITE << "  note_on_at(gen, note, time, vel=, dur=) " << COOL_COLOR_ORANGE << "- Schedule note\n";
  ss << ANSI_COLOR_WHITE << "  note_off(gen, note)                     " << COOL_COLOR_ORANGE << "- Stop note\n";
  ss << ANSI_COLOR_WHITE << "  note_off_at(gen, note, time)            " << COOL_COLOR_ORANGE << "- Schedule note off\n";
  ss << ANSI_COLOR_WHITE << "  stop(gen)                               " << COOL_COLOR_ORANGE << "- Stop all notes\n";
  ss << ANSI_COLOR_WHITE << "  solo(gen), unsolo()                     " << COOL_COLOR_ORANGE << "- Solo/unsolo\n";
  ss << ANSI_COLOR_WHITE << "  play_array(gen, notes)                  " << COOL_COLOR_ORANGE << "- Spread array evenly across one bar\n";
  ss << ANSI_COLOR_WHITE << "  play_array_over(gen, notes, times)      " << COOL_COLOR_ORANGE << "- Play array 'times' times within one bar\n";
  ss << ANSI_COLOR_WHITE << "  stepn(seq)                              " << COOL_COLOR_ORANGE << "- Advance step sequencer\n\n";

  ss << COOL_COLOR_GREEN << "STRINGS / UTILITY\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  lowercase(str), uppercase(str)  " << COOL_COLOR_ORANGE << "- Case conversion\n";
  ss << ANSI_COLOR_WHITE << "  print(val)                      " << COOL_COLOR_ORANGE << "- Print to console\n";
  ss << ANSI_COLOR_WHITE << "  log(val, ...)                   " << COOL_COLOR_ORANGE << "- Show on the status bar (no scrolling); log() clears\n";
  ss << ANSI_COLOR_WHITE << "  type(val)                       " << COOL_COLOR_ORANGE << "- Returns type of value\n";
  ss << ANSI_COLOR_WHITE << "  now()                           " << COOL_COLOR_ORANGE << "- Current audio tick\n";
  ss << ANSI_COLOR_WHITE << "  funcz()                         " << COOL_COLOR_ORANGE << "- List environment variables\n\n";

  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_generators() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nSOUND GENERATORS\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  drumsynth()            " << COOL_COLOR_ORANGE << "- Drum synthesizer (9 voices: bd sd cp hh oh fm1-3 lz)\n";
  ss << ANSI_COLOR_WHITE << "  fmsynth()              " << COOL_COLOR_ORANGE << "- 4-operator FM synth\n";
  ss << ANSI_COLOR_WHITE << "  subsynth()             " << COOL_COLOR_ORANGE << "- Subtractive synth\n";
  ss << ANSI_COLOR_WHITE << "  wavsynth()             " << COOL_COLOR_ORANGE << "- Wavetable/sample synth (8-voice poly)\n";
  ss << ANSI_COLOR_WHITE << "  loop(file)             " << COOL_COLOR_ORANGE << "- Granular looper\n";
  ss << ANSI_COLOR_WHITE << "  cloud(file)            " << COOL_COLOR_ORANGE << "- Playable grain cloud (notes pick grain pitches)\n";
  ss << ANSI_COLOR_WHITE << "  sample(path)           " << COOL_COLOR_ORANGE << "- One-shot sample player\n";
  ss << ANSI_COLOR_WHITE << "  imagesounder(file)     " << COOL_COLOR_ORANGE << "- Image-as-spectrogram synthesizer\n\n";
  ss << COOL_COLOR_GREEN << "  Common to all generators:\n";
  ss << ANSI_COLOR_WHITE << "  vol <gen> <val>        " << COOL_COLOR_ORANGE << "- Volume (0.0-1.0+)\n";
  ss << ANSI_COLOR_WHITE << "  pan <gen> <val>        " << COOL_COLOR_ORANGE << "- Pan (-1.0=L, 0=centre, 1.0=R)\n";
  ss << ANSI_COLOR_WHITE << "  add_fx(gen, fx_name)   " << COOL_COLOR_ORANGE << "- Add effect\n";
  ss << ANSI_COLOR_WHITE << "  clear_fx(gen, ...)     " << COOL_COLOR_ORANGE << "- Remove all effects (no args: all gens)\n";
  ss << ANSI_COLOR_WHITE << "  set gen:param val      " << COOL_COLOR_ORANGE << "- Set parameter\n";
  ss << ANSI_COLOR_WHITE << "  info gen               " << COOL_COLOR_ORANGE << "- Show all parameters\n";
  ss << ANSI_COLOR_WHITE << "  load_preset(gen, name) " << COOL_COLOR_ORANGE << "- Load preset\n";
  ss << ANSI_COLOR_WHITE << "  save_preset(gen, name) " << COOL_COLOR_ORANGE << "- Save preset\n\n";
  ss << COOL_COLOR_GREEN << "  For detailed params:\n";
  ss << ANSI_COLOR_WHITE << "  help fmsynth      " << COOL_COLOR_ORANGE << "- 4-op FM synth params in full\n";
  ss << ANSI_COLOR_WHITE << "  help subsynth     " << COOL_COLOR_ORANGE << "- subtractive synth params\n";
  ss << ANSI_COLOR_WHITE << "  help drumsynth    " << COOL_COLOR_ORANGE << "- drum voices in depth\n";
  ss << ANSI_COLOR_WHITE << "  help wavsynth     " << COOL_COLOR_ORANGE << "- wavetable/sample synth\n";
  ss << ANSI_COLOR_WHITE << "  help looper           " << COOL_COLOR_ORANGE << "- granular looper\n";
  ss << ANSI_COLOR_WHITE << "  help cloud            " << COOL_COLOR_ORANGE << "- playable grain cloud\n";
  ss << ANSI_COLOR_WHITE << "  help imagesounder     " << COOL_COLOR_ORANGE << "- image-as-spectrogram synth\n";
  ss << ANSI_COLOR_WHITE << "  help fx               " << COOL_COLOR_ORANGE << "- all effects\n\n";
  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_looper() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nGRANULAR LOOPER\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  let x = loop(file)        " << COOL_COLOR_ORANGE << "- Create granular looper from sample\n";
  ss << ANSI_COLOR_WHITE << "  set x:len 2               " << COOL_COLOR_ORANGE << "- Loop length in bars (default 1)\n";
  ss << ANSI_COLOR_WHITE << "  set x:speed 0.5           " << COOL_COLOR_ORANGE << "- Playback speed multiplier\n";
  ss << ANSI_COLOR_WHITE << "  set x:pitch 0.5           " << COOL_COLOR_ORANGE << "- Pitch ratio\n";
  ss << ANSI_COLOR_WHITE << "  set x:mode 0              " << COOL_COLOR_ORANGE << "- Loop mode: 0=loop 1=static 2=smudge\n";
  ss << ANSI_COLOR_WHITE << "  set x:reverse 1           " << COOL_COLOR_ORANGE << "- Reverse playback\n\n";

  ss << COOL_COLOR_GREEN << "  Rhythmic FX (trigger on next bar):\n";
  ss << ANSI_COLOR_WHITE << "  set x:scramble 1          " << COOL_COLOR_ORANGE << "- Randomly reorder 16 slices\n";
  ss << ANSI_COLOR_WHITE << "  set x:stutter 1           " << COOL_COLOR_ORANGE << "- Random stutter repeats\n";
  ss << ANSI_COLOR_WHITE << "  set x:strobe 1            " << COOL_COLOR_ORANGE << "- Alternate anchor slice and sequence\n";
  ss << ANSI_COLOR_WHITE << "  set x:gate 1              " << COOL_COLOR_ORANGE << "- Rhythmic gating\n";
  ss << ANSI_COLOR_WHITE << "  set x:speedulate 1        " << COOL_COLOR_ORANGE << "- Half/double speed slice remapping\n";
  ss << ANSI_COLOR_WHITE << "  set x:slowdown 1          " << COOL_COLOR_ORANGE << "- Decelerate into stutter\n";
  ss << ANSI_COLOR_WHITE << "  set x:repeat 1            " << COOL_COLOR_ORANGE << "- Beat repeat: lock and loop a section\n\n";

  ss << COOL_COLOR_GREEN << "  Pitch FX (trigger on next bar):\n";
  ss << ANSI_COLOR_WHITE << "  set x:pitch_ramp 1        " << COOL_COLOR_ORANGE << "- Pitch ramps up/down across bar\n";
  ss << ANSI_COLOR_WHITE << "  set x:octave_jump 1       " << COOL_COLOR_ORANGE << "- Random octave shifts per slice\n";
  ss << ANSI_COLOR_WHITE << "  set x:pitch_staircase 1   " << COOL_COLOR_ORANGE << "- Semitone steps across bar\n\n";

  ss << COOL_COLOR_GREEN << "  Granular engine (global — applies to all buffers):\n";
  ss << ANSI_COLOR_WHITE << "  set x:grains_per_sec 15   " << COOL_COLOR_ORANGE << "- Grain density\n";
  ss << ANSI_COLOR_WHITE << "  set x:grain_dur_ms 80     " << COOL_COLOR_ORANGE << "- Grain duration in ms\n";
  ss << ANSI_COLOR_WHITE << "  set x:grain_overlap 0.2   " << COOL_COLOR_ORANGE << "- Overlap (0.0-0.9, default 0.2)\n";
  ss << ANSI_COLOR_WHITE << "  set x:grain_env 0         " << COOL_COLOR_ORANGE << "- Envelope: 0=Tukey 1=Hann\n";
  ss << ANSI_COLOR_WHITE << "  set x:grain_spray_ms 10   " << COOL_COLOR_ORANGE << "- Random position spray in ms\n";
  ss << ANSI_COLOR_WHITE << "  set x:quasi_grain_fudge 0 " << COOL_COLOR_ORANGE << "- Duration randomisation\n\n";

  ss << COOL_COLOR_GREEN << "  Multi-buffer:\n";
  ss << ANSI_COLOR_WHITE << "  add_buf(x, \"file\")           " << COOL_COLOR_ORANGE << "- Add source buffer\n";
  ss << ANSI_COLOR_WHITE << "  set x:primary 1             " << COOL_COLOR_ORANGE << "- Set buf[1] as primary (drives timing/FX)\n";
  ss << ANSI_COLOR_WHITE << "  set x:buf[N]:pitch 1.5      " << COOL_COLOR_ORANGE << "- Per-buffer pitch ratio\n";
  ss << ANSI_COLOR_WHITE << "  set x:buf[N]:speed 0.5      " << COOL_COLOR_ORANGE << "- Per-buffer speed multiplier\n";
  ss << ANSI_COLOR_WHITE << "  set x:buf[N]:gain 0.8       " << COOL_COLOR_ORANGE << "- Per-buffer amplitude (0.0+)\n";
  ss << ANSI_COLOR_WHITE << "  set x:buf[N]:distortion 0.5 " << COOL_COLOR_ORANGE << "- Per-buffer soft-clip distortion (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set x:buf[N]:len 2          " << COOL_COLOR_ORANGE << "- Per-buffer loop length in bars\n";
  ss << ANSI_COLOR_WHITE << "  set x:buf[N]:poffset 4      " << COOL_COLOR_ORANGE << "- Per-buffer pattern offset (0-15)\n";
  ss << ANSI_COLOR_WHITE << "  set x:buf[N]:plooplen 8     " << COOL_COLOR_ORANGE << "- Per-buffer pattern loop length (1-16)\n";
  ss << ANSI_COLOR_WHITE << "  set x:buf[N]:pinc 2         " << COOL_COLOR_ORANGE << "- Per-buffer pattern step increment\n\n";

  ss << COOL_COLOR_GREEN << "  shhh mode (per-grain loudness-based source selection):\n";
  ss << ANSI_COLOR_WHITE << "  set x:shhh 1               " << COOL_COLOR_ORANGE << "- 1=quietest 2=loudest 0=off\n";
  ss << ANSI_COLOR_WHITE << "  set x:shhh_window_ms 80    " << COOL_COLOR_ORANGE << "- RMS window in ms (0=grain_dur)\n\n";

  ss << COOL_COLOR_GREEN << "  Buffer xfader (constant-power, independent of shhh):\n";
  ss << ANSI_COLOR_WHITE << "  set x:xfl 0                " << COOL_COLOR_ORANGE << "- Assign buf to xfader Left side\n";
  ss << ANSI_COLOR_WHITE << "  set x:xfr 1                " << COOL_COLOR_ORANGE << "- Assign buf to xfader Right side\n";
  ss << ANSI_COLOR_WHITE << "  set x:xfpos -1             " << COOL_COLOR_ORANGE << "- Position (-1=L, 0=centre, 1=R)\n";
  ss << ANSI_COLOR_WHITE << "  set x:xfspeed 0.002        " << COOL_COLOR_ORANGE << "- Ramp rate (position units per sample)\n";
  ss << ANSI_COLOR_WHITE << "  set x:xfclear 1            " << COOL_COLOR_ORANGE << "- Clear assignments, reset to centre\n\n";

  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_drums() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nDRUM SYNTH\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  let d = drumsynth()              " << COOL_COLOR_ORANGE << "- Create drum machine\n";
  ss << ANSI_COLOR_WHITE << "  load_preset(d, \"TR808\")          " << COOL_COLOR_ORANGE << "- Load kit preset\n";
  ss << ANSI_COLOR_WHITE << "  list_presets(d)                  " << COOL_COLOR_ORANGE << "- List all kit presets\n";
  ss << ANSI_COLOR_WHITE << "  list_presets(d, \"bd\")            " << COOL_COLOR_ORANGE << "- List presets for one voice\n";
  ss << ANSI_COLOR_WHITE << "  save_drum_part(d, \"MY\", \"bd\")    " << COOL_COLOR_ORANGE << "- Save one voice to preset\n";
  ss << ANSI_COLOR_WHITE << "  load_drum_part(d, \"TR808\", \"bd\") " << COOL_COLOR_ORANGE << "- Load one voice from preset\n";
  ss << ANSI_COLOR_WHITE << "  rand(d)                          " << COOL_COLOR_ORANGE << "- Random kit (keeps vol/pan/delay)\n";
  ss << ANSI_COLOR_WHITE << "  rand(d, \"sd\")                    " << COOL_COLOR_ORANGE << "- Re-roll one voice only\n";
  ss << ANSI_COLOR_WHITE << "  add_fx(d, \"sidechain\", d, \"bd\")  " << COOL_COLOR_ORANGE << "- Sidechain from specific voice\n\n";
  ss << ANSI_COLOR_WHITE << "  Voices (MIDI note): bd=0 sd=1 cp=2 hh=3 oh=4 fm1=5 fm2=6 fm3=7 lz=8\n\n";

  ss << COOL_COLOR_GREEN << "  Kick drum:\n";
  ss << ANSI_COLOR_WHITE << "  set d:bd_noise_en 1           " << COOL_COLOR_ORANGE << "- Enable noise transient layer\n";
  ss << ANSI_COLOR_WHITE << "  set d:bd_pitch_env2_range 38  " << COOL_COLOR_ORANGE << "- Fast pitch spike depth (semitones)\n";
  ss << ANSI_COLOR_WHITE << "  set d:bd_pitch_env2_decay 8   " << COOL_COLOR_ORANGE << "- Fast pitch spike decay (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set d:bd_chirp_en 1           " << COOL_COLOR_ORANGE << "- Enable chirp (exp freq sweep)\n";
  ss << ANSI_COLOR_WHITE << "  set d:bd_chirp_start 3000     " << COOL_COLOR_ORANGE << "- Chirp start freq (Hz)\n";
  ss << ANSI_COLOR_WHITE << "  set d:bd_chirp_end 200        " << COOL_COLOR_ORANGE << "- Chirp end freq (Hz)\n";
  ss << ANSI_COLOR_WHITE << "  set d:bd_chirp_decay 10       " << COOL_COLOR_ORANGE << "- Chirp sweep duration (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set d:bd_mod_en 1             " << COOL_COLOR_ORANGE << "- Enable FM modulator\n";
  ss << ANSI_COLOR_WHITE << "  set d:bd_mod_freq 140         " << COOL_COLOR_ORANGE << "- FM modulator freq (Hz)\n";
  ss << ANSI_COLOR_WHITE << "  set d:bd_mod_index 200        " << COOL_COLOR_ORANGE << "- FM depth in Hz (try 50-2000)\n";
  ss << ANSI_COLOR_WHITE << "  set d:bd_mod_decay 200        " << COOL_COLOR_ORANGE << "- FM envelope decay (ms)\n\n";

  ss << COOL_COLOR_GREEN << "  Snare:\n";
  ss << ANSI_COLOR_WHITE << "  set d:sd_pitch_eg_depth 8     " << COOL_COLOR_ORANGE << "- Upward pitch sweep (semitones, 0=off)\n";
  ss << ANSI_COLOR_WHITE << "  set d:sd_pitch_eg_decay 25    " << COOL_COLOR_ORANGE << "- Pitch sweep decay (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set d:sd_hi_ratio 2.3         " << COOL_COLOR_ORANGE << "- Hi osc ratio (default 2.0, 2.3=SC-style)\n";
  ss << ANSI_COLOR_WHITE << "  set d:sd_psat_en 1            " << COOL_COLOR_ORANGE << "- Parallel tanh saturation\n";
  ss << ANSI_COLOR_WHITE << "  set d:sd_psat_drive 4.47      " << COOL_COLOR_ORANGE << "- Saturation pre-gain\n";
  ss << ANSI_COLOR_WHITE << "  set d:sd_psat_blend 0.316     " << COOL_COLOR_ORANGE << "- Saturation wet blend\n\n";

  ss << COOL_COLOR_GREEN << "  Hi-Hat / Open Hat (replace hh_ with oh_ for open hat):\n";
  ss << ANSI_COLOR_WHITE << "  set d:hh_decay 10             " << COOL_COLOR_ORANGE << "- Decay (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set d:hh_sqamp 0.5            " << COOL_COLOR_ORANGE << "- Square bank amplitude\n";
  ss << ANSI_COLOR_WHITE << "  set d:hh_midf 8000            " << COOL_COLOR_ORANGE << "- BPF centre (Hz)\n";
  ss << ANSI_COLOR_WHITE << "  set d:hh_midf_q 3             " << COOL_COLOR_ORANGE << "- BPF resonance (higher=more sizzle)\n";
  ss << ANSI_COLOR_WHITE << "  set d:hh_hif 7000             " << COOL_COLOR_ORANGE << "- HPF cutoff (Hz)\n\n";

  ss << COOL_COLOR_GREEN << "  Clap (four-voice, TR-808 style):\n";
  ss << ANSI_COLOR_WHITE << "  set d:cp_tone 1200             " << COOL_COLOR_ORANGE << "- Band-pass centre (Hz): the clap's colour, all voices\n";
  ss << ANSI_COLOR_WHITE << "  set d:cp_fq 5                  " << COOL_COLOR_ORANGE << "- Band-pass Q 1-10: low = wide/splashy, high = narrow/boxy\n";
  ss << ANSI_COLOR_WHITE << "  set d:cp_lfo_rate 4            " << COOL_COLOR_ORANGE << "- Level flutter rate (Hz), all voices\n";
  ss << ANSI_COLOR_WHITE << "  set d:cp_vol 0.75              " << COOL_COLOR_ORANGE << "- Clap volume, all four voices incl. the tail\n";
  ss << ANSI_COLOR_WHITE << "  set d:cp_v2_delay 12          " << COOL_COLOR_ORANGE << "- Voice 2 delay (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set d:cp_v2_vol 0.7           " << COOL_COLOR_ORANGE << "- Voice 2 volume\n";
  ss << ANSI_COLOR_WHITE << "  set d:cp_v2_attack 15         " << COOL_COLOR_ORANGE << "- Voice 2 attack (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set d:cp_v2_decay 150         " << COOL_COLOR_ORANGE << "- Voice 2 decay (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set d:cp_v4_delay 30          " << COOL_COLOR_ORANGE << "- Voice 4 delay (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set d:cp_v4_decay 400         " << COOL_COLOR_ORANGE << "- Voice 4 decay (longer = reverb tail)\n\n";

  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_wavsynth() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nWAVSYNTH — WAVETABLE / SAMPLE SYNTH\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  let s = wavsynth()           " << COOL_COLOR_ORANGE << "- Create synth (8-voice polyphonic)\n";
  ss << ANSI_COLOR_WHITE << "  add_buf(s, \"waves/sine.wav\") " << COOL_COLOR_ORANGE << "- Load waveform or sample\n\n";
  ss << COOL_COLOR_GREEN << "  Modes:\n";
  ss << ANSI_COLOR_WHITE << "  set s:mode 0  " << COOL_COLOR_ORANGE << "- Wavetable: cycles buffer at note frequency (default)\n";
  ss << ANSI_COLOR_WHITE << "  set s:mode 1  " << COOL_COLOR_ORANGE << "- Sample: plays at pitches relative to root note\n\n";
  ss << COOL_COLOR_GREEN << "  ADSR:\n";
  ss << ANSI_COLOR_WHITE << "  set s:attack  10   " << COOL_COLOR_ORANGE << "- Attack  (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set s:decay   200  " << COOL_COLOR_ORANGE << "- Decay   (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set s:sustain 0.7  " << COOL_COLOR_ORANGE << "- Sustain (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set s:release 300  " << COOL_COLOR_ORANGE << "- Release (ms)\n\n";
  ss << COOL_COLOR_GREEN << "  Filter (Moog ladder):\n";
  ss << ANSI_COLOR_WHITE << "  set s:cutoff 4000  " << COOL_COLOR_ORANGE << "- Cutoff (Hz, default 18000=open)\n";
  ss << ANSI_COLOR_WHITE << "  set s:q      3.0   " << COOL_COLOR_ORANGE << "- Resonance (1.0-10.0)\n\n";
  ss << COOL_COLOR_GREEN << "  Sample mode:\n";
  ss << ANSI_COLOR_WHITE << "  set s:root 60  " << COOL_COLOR_ORANGE << "- MIDI note that plays at 1x speed (default C4)\n";
  ss << ANSI_COLOR_WHITE << "  set s:loop 0   " << COOL_COLOR_ORANGE << "- 0=one-shot, 1=loop\n\n";
  ss << COOL_COLOR_GREEN << "  Wavetable morphing (multiple buffers):\n";
  ss << ANSI_COLOR_WHITE << "  add_buf(s, \"waves/saw.wav\")   " << COOL_COLOR_ORANGE << "- Add second waveform\n";
  ss << ANSI_COLOR_WHITE << "  set s:morph 0.5              " << COOL_COLOR_ORANGE << "- Crossfade between buffers (0.0-1.0)\n\n";
  ss << COOL_COLOR_ORANGE << "  Example:\n"
     << "    let s = wavsynth();\n"
     << "    add_buf(s, \"perc/vocal.wav\");\n"
     << "    set s:mode 1; set s:root 60;\n"
     << "    note_on(s, 60); note_on(s, 64); note_on(s, 67);\n\n";
  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_mixer() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nMIXER / ROUTING\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  send(effect, gen)         " << COOL_COLOR_ORANGE << "- Send generator to effect (default level 0.4)\n";
  ss << ANSI_COLOR_WHITE << "  send(effect, gen, level)  " << COOL_COLOR_ORANGE << "- Send with explicit intensity (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set_send(gen, fx, level)  " << COOL_COLOR_ORANGE << "- Update send intensity (fx: \"delay\"/\"reverb\"/\"distort\")\n";
  ss << COOL_COLOR_ORANGE << "    // ps shows each generator's active sends (e.g. sends: dly:0.40)\n";
  ss << ANSI_COLOR_WHITE << "  add_fx(gen, fx_name)   " << COOL_COLOR_ORANGE << "- Add effect to generator\n";
  ss << ANSI_COLOR_WHITE << "  clear_fx(gen, ...)     " << COOL_COLOR_ORANGE << "- Remove all effects (no args: all gens)\n";
  ss << ANSI_COLOR_WHITE << "  mvol(volume)           " << COOL_COLOR_ORANGE << "- Master volume (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  monitor(filepath)      " << COOL_COLOR_ORANGE << "- Monitor file for live coding\n\n";
  ss << COOL_COLOR_GREEN << "  Granulate FX:\n";
  ss << ANSI_COLOR_WHITE << "  add_fx(gen, \"gran\")              " << COOL_COLOR_ORANGE << "- Live granular FX\n";
  ss << ANSI_COLOR_WHITE << "  set gen:fx0:wet 0.5             " << COOL_COLOR_ORANGE << "- Dry/wet mix\n";
  ss << ANSI_COLOR_WHITE << "  set gen:fx0:grain_overlap 0.5   " << COOL_COLOR_ORANGE << "- Grain overlap\n";
  ss << ANSI_COLOR_WHITE << "  set gen:fx0:grain_env 1         " << COOL_COLOR_ORANGE << "- 0=Tukey 1=Hann\n";
  ss << ANSI_COLOR_WHITE << "  set gen:fx0:grains_per_sec 15   " << COOL_COLOR_ORANGE << "- Grain density\n";
  ss << ANSI_COLOR_WHITE << "  set gen:fx0:grain_dur_ms 80     " << COOL_COLOR_ORANGE << "- Grain duration\n";
  ss << ANSI_COLOR_WHITE << "  set gen:fx0:grain_spray_ms 10   " << COOL_COLOR_ORANGE << "- Position randomisation\n\n";

  ss << COOL_COLOR_GREEN << "CROSSFADER\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  xassign(ch, gen)   " << COOL_COLOR_ORANGE << "- Assign generator to xfader channel (0=L, 1=R)\n";
  ss << ANSI_COLOR_WHITE << "  xremove(ch, gen)   " << COOL_COLOR_ORANGE << "- Remove generator from xfader channel\n";
  ss << ANSI_COLOR_WHITE << "  xclear()           " << COOL_COLOR_ORANGE << "- Clear all xfader assignments\n";
  ss << ANSI_COLOR_WHITE << "  xfade(direction)   " << COOL_COLOR_ORANGE << "- Crossfade toward LEFT(0) or RIGHT(1)\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:xfader:fade_tics 3840 " << COOL_COLOR_ORANGE << "- Fade length in ticks (default 1: instant)\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:xfader:xpos 0         " << COOL_COLOR_ORANGE << "- Move to any position, -1 (left) to 1 (right)\n";
  ss << ANSI_COLOR_WHITE << "  help xfader        " << COOL_COLOR_ORANGE << "- Full guide with an example\n\n";

  ss << COOL_COLOR_GREEN << "SCHEDULING\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  sched(delay, start, end, time, action) " << COOL_COLOR_ORANGE << "- Parameter automation\n";
  ss << ANSI_COLOR_WHITE << "    e.g. sched(0, 0.8, 0.2, pp*16, \"vol dx %\") " << COOL_COLOR_ORANGE << "- fade dx out over one bar\n\n";
  ss << ANSI_COLOR_WHITE << "  p1 < <timer> <bars> \"<vals>\" \"<cmd %>\" " << COOL_COLOR_ORANGE << "- Command process; % = current value\n";
  ss << ANSI_COLOR_WHITE << "    osc 8 \"0.1 0.6\" \"vol hh %\"         " << COOL_COLOR_ORANGE << "- sweep back and forth, 8 bars each way\n";
  ss << ANSI_COLOR_WHITE << "    ramp 4 \"0 1\" \"vol dx %\"            " << COOL_COLOR_ORANGE << "- 0 to 1 over 4 bars, then hold\n";
  ss << ANSI_COLOR_WHITE << "    over 4 \"0 1\" \"vol dx %\"            " << COOL_COLOR_ORANGE << "- 0 to 1 over 4 bars, then repeat\n";
  ss << ANSI_COLOR_WHITE << "    every 3 \"1\" \"set per:stutter %\"    " << COOL_COLOR_ORANGE << "- run once every 3 bars\n";
  ss << ANSI_COLOR_WHITE << "    every 2 \"1 2\" \"set per:pitch %\"    " << COOL_COLOR_ORANGE << "- cycles values: 1, 2, 1, 2...\n\n";

  ss << COOL_COLOR_GREEN << "ANALYSIS\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  spectrum(gen, bands=16) " << COOL_COLOR_ORANGE << "- Array of 8/16/32 band levels (0-1, low to high)\n";
  ss << ANSI_COLOR_WHITE << "    e.g. set mixer:delay:fb spectrum(per, 8)[6] * 90 " << COOL_COLOR_ORANGE << "- drive delay from highs\n";
  ss << ANSI_COLOR_WHITE << "    e.g. draw_array(spectrum(per, 16), 8, \"per\", row=1) " << COOL_COLOR_ORANGE << "- show it\n";
  ss << ANSI_COLOR_WHITE << "    results also go to connected websocket clients " << COOL_COLOR_ORANGE << "- see them in jsEQ\n\n";

  ss << COOL_COLOR_GREEN << "MIDI\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  See: help midi        " << COOL_COLOR_ORANGE << "- Full MIDI reference (init, record, CC map, conversion)\n\n";

  ss << COOL_COLOR_GREEN << "GLOBAL SENDS\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  global_reverb(amt)      " << COOL_COLOR_ORANGE << "- Route full dry mix into global reverb (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  global_delay(amt)       " << COOL_COLOR_ORANGE << "- Route full dry mix into global delay (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  global_eq(amt)          " << COOL_COLOR_ORANGE << "- Route full dry mix into global DJ EQ (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  global_reverb_fb(amt)   " << COOL_COLOR_ORANGE << "- Feed reverb output back into reverb (0.0-0.98)\n";
  ss << ANSI_COLOR_WHITE << "  global_delay_fb(amt)    " << COOL_COLOR_ORANGE << "- Feed delay output back into delay (0.0-0.98)\n";
  ss << ANSI_COLOR_WHITE << "  global_eq_fb(amt)       " << COOL_COLOR_ORANGE << "- Feed EQ output back into EQ (0.0-0.98)\n";
  ss << COOL_COLOR_ORANGE << "  // Additive — per-generator sends still apply\n";
  ss << COOL_COLOR_ORANGE << "  // ps shows global sends and per-FX routing in the header\n";
  ss << COOL_COLOR_ORANGE << "  // Example: slowly suck everything into a reverb swoosh:\n";
  ss << COOL_COLOR_ORANGE << "  sched(0, 0.0, 1.0, pp*32, \"global_reverb %\") // fade in\n";
  ss << COOL_COLOR_ORANGE << "  global_reverb_fb(0.6)                        // bloom\n";
  ss << COOL_COLOR_ORANGE << "  sched(pp*32, 1.0, 0.0, pp*32, \"global_reverb %\") // fade out\n\n";

  ss << COOL_COLOR_GREEN << "MASTER COMPRESSOR\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:comp:on 1          " << COOL_COLOR_ORANGE << "- On/off (off by default; switches without a click)\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:comp:threshold -12 " << COOL_COLOR_ORANGE << "- dB where it starts working (-60 to 0)\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:comp:ratio 2       " << COOL_COLOR_ORANGE << "- 1-20 (2-4 = glue, 10+ = squash)\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:comp:attack 10     " << COOL_COLOR_ORANGE << "- ms (0.1-100; longer lets drum hits through)\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:comp:release 150   " << COOL_COLOR_ORANGE << "- ms (10-2000)\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:comp:knee 6        " << COOL_COLOR_ORANGE << "- dB of soft knee (0-24; 0 = hard)\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:comp:makeup 3      " << COOL_COLOR_ORANGE << "- dB of gain after compressing (0-24)\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:comp:mix 1         " << COOL_COLOR_ORANGE << "- Dry/wet, 0-1 (below 1 = parallel compression)\n";
  ss << COOL_COLOR_ORANGE << "  // On the final mix after the send FX, before master volume. Stereo-\n";
  ss << COOL_COLOR_ORANGE << "  // linked: the louder side sets the gain for both. ps shows the live\n";
  ss << COOL_COLOR_ORANGE << "  // gain reduction (GR). mixer:compressor:<param> works too.\n\n";

  ss << COOL_COLOR_GREEN << "FILTERS / EQ\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  add_fx(inst, \"djeq\")       " << COOL_COLOR_ORANGE << "- DJ-style 2-band EQ\n";
  ss << ANSI_COLOR_WHITE << "  set inst:fx0:lo <hz>       " << COOL_COLOR_ORANGE << "- HPF cutoff (bass cut, default 80=open)\n";
  ss << ANSI_COLOR_WHITE << "  set inst:fx0:hi <hz>       " << COOL_COLOR_ORANGE << "- LPF cutoff (treble cut, default 18000=open)\n\n";

  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_phasor() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nPHASOR — CYCLIC RAMP SIGNAL\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  let p = phasor(steps)    " << COOL_COLOR_ORANGE << "- Create ramp: 0.0→1.0 over 'steps' MIDI ticks\n";
  ss << ANSI_COLOR_WHITE << "  signal_from(p)           " << COOL_COLOR_ORANGE << "- Advance and read current phase (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  change_steps(p, steps)   " << COOL_COLOR_ORANGE << "- Retune cycle length live (phase preserved)\n";
  ss << ANSI_COLOR_WHITE << "  reset(p)                 " << COOL_COLOR_ORANGE << "- Snap phase back to 0\n";
  ss << ANSI_COLOR_WHITE << "  steps: 3840=1bar  1920=halfbar  960=beat  7680=2bars\n\n";

  ss << COOL_COLOR_GREEN << "RAMP HELPERS  (in startup.sb — always available)\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n"
     << "  Call each one in setup() - every call makes an independent helper\n"
     << "  that keeps its own state between ticks and bars.\n\n";

  ss << COOL_COLOR_GREEN << "  ramp_rate()  — a new ramp at a different speed\n";
  ss << ANSI_COLOR_WHITE
     << "  Returns fn(ramp, rate): a 0→1 ramp running `rate` times as fast as\n"
     << "  the input ramp. The rate can change on every call.\n\n"
     << "  rate = N    → N cycles per input cycle, triggers evenly spaced\n"
     << "  rate = Q/P  → Q/P cycles; the phase drifts and the pattern repeats\n"
     << "                every P input cycles (irrational euclidean feel)\n"
     << "  rate < 1    → slower, e.g. 0.5 = one cycle every 2 bars\n\n";
  ss << COOL_COLOR_ORANGE
     << "    let sub = ramp_rate();\n"
     << "    let s = sub(ramp, 3);     // 3 even triggers per bar\n"
     << "    let s = sub(ramp, 8/3);   // ~2.67/bar, repeats every 3 bars\n\n";

  ss << COOL_COLOR_GREEN << "  wrap_trigger()  — fire once per cycle\n";
  ss << ANSI_COLOR_WHITE
     << "  Returns fn(ramp): true once per cycle, when the ramp wraps from\n"
     << "  1 back to 0. Combine with ramp_rate to trigger notes at any\n"
     << "  rhythmic subdivision.\n\n";
  ss << COOL_COLOR_ORANGE
     << "    let hit = wrap_trigger();\n"
     << "    if (hit(s)) { note_on_at(sg, 60, i); }\n\n";

  ss << COOL_COLOR_GREEN << "  ramp_slope()  — how fast a ramp is moving\n";
  ss << ANSI_COLOR_WHITE
     << "  Returns fn(ramp): how much the ramp moved since the last call\n"
     << "  (~1/steps per tick). Handles the 1→0 wrap, so there's no spike.\n"
     << "  ramp_rate uses it internally.\n\n";
  ss << COOL_COLOR_ORANGE
     << "    let slope = ramp_slope();\n"
     << "    let ds = slope(sig);   // ~0.00026/tick for steps=3840\n\n";

  ss << ANSI_COLOR_WHITE
     << "  Old names still work: ramp_div_factory (ratio divides the speed,\n"
     << "  so 1/3 = 3 per bar), ramp2trigger_factory, ramp2slope_factory.\n\n";

  ss << COOL_COLOR_GREEN << "FULL EXAMPLE — phazor_draw\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << COOL_COLOR_ORANGE
     << "  let phazor_draw = comp()\n"
     << "  {\n"
     << "    setup()\n"
     << "    {\n"
     << "      let fullramp = phasor(32);     // master 1-bar ramp, 32 steps\n"
     << "      let sub1 = ramp_rate();        // each keeps its own state\n"
     << "      let sub2 = ramp_rate();\n"
     << "      let sub3 = ramp_rate();\n"
     << "      let hit1 = wrap_trigger();\n"
     << "      let hit2 = wrap_trigger();\n"
     << "      let hit3 = wrap_trigger();\n"
     << "    }\n"
     << "    run()\n"
     << "    {\n"
     << "      for (let i = 0; i < 32; i++) {   // 120 ticks per step\n"
     << "        let rampval  = signal_from(fullramp);\n"
     << "        let out_sig1 = sub1(rampval, 8/3);                // ~2.67/bar\n"
     << "        let out_sig2 = sub2(rampval, 5);                  // 5/bar\n"
     << "        let out_sig3 = sub3(out_sig1, 1 + 4 * out_sig2);  // FM!\n"
     << "        draw_plot(rampval,  32, \"r  \", at=i*120, row=1);\n"
     << "        draw_plot(out_sig1, 32, \"s1 \", at=i*120, row=2);\n"
     << "        draw_plot(out_sig2, 32, \"s2 \", at=i*120, row=3);\n"
     << "        draw_plot(out_sig3, 32, \"s3 \", at=i*120, row=4);\n"
     << "        if (hit1(out_sig1)) { print(\"s1 NOTEON:\", i); }\n"
     << "        if (hit2(out_sig2)) { print(\"s2 NOTEON:\", i); }\n"
     << "        if (hit3(out_sig3)) { print(\"s3 NOTEON:\", i); }\n"
     << "      }\n"
     << "    }\n"
     << "  }\n\n";
  ss << COOL_COLOR_GREEN << "  phasor(32) — 32 steps per bar\n";
  ss << ANSI_COLOR_WHITE
     << "  Calculating 32 times a bar instead of every tick (3840) is much\n"
     << "  lighter on the CPU and sounds the same. Each step is 120 ticks,\n"
     << "  hence at=i*120. Keep ramps under ~16 cycles/bar (half the steps)\n"
     << "  or wrap_trigger can miss wraps; use phasor(64) etc. for faster.\n\n";
  ss << COOL_COLOR_GREEN << "  out_sig3 — modulated rate (FM ramp)\n";
  ss << ANSI_COLOR_WHITE
     << "  sub3 takes out_sig1 as its *input* and 1 + 4 * out_sig2 as its\n"
     << "  *rate*. out_sig2 is itself a 0→1 ramp cycling 5x/bar, so the rate\n"
     << "  sweeps from 1x up to 5x, five times a bar.\n\n"
     << "  Effect: at the start of each out_sig2 cycle out_sig3 follows\n"
     << "  out_sig1 1:1; as out_sig2 rises it speeds up to 5x, so its\n"
     << "  triggers bunch up towards the end of each out_sig2 cycle, then\n"
     << "  spread out again. This is the ramp equivalent of FM synthesis —\n"
     << "  using one signal to modulate the frequency of another.\n\n";

  ss << COOL_COLOR_GREEN << "VISUALIZATION\n"
     << ANSI_COLOR_WHITE << "  To watch these signals, see " << COOL_COLOR_ORANGE << "help viz\n\n";

  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_viz() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nVISUALIZATION — live displays in the terminal\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE
     << "  Values are 0.0-1.0 (anything outside is clamped). Scale others first,\n"
     << "  e.g. (sin(x) + 1) / 2  or  scale(v, low, high, 0, 1).\n\n";

  ss << COOL_COLOR_GREEN << "  Functions\n";
  ss << ANSI_COLOR_WHITE << "  draw_bar(val, width, \"label\", at=, row=)\n"
     << COOL_COLOR_ORANGE << "      One value as a level meter. Green < 0.5, yellow < 0.8, red above.\n";
  ss << ANSI_COLOR_WHITE << "  draw_plot(val, width, \"label\", at=, row=)\n"
     << COOL_COLOR_ORANGE << "      Scrolling sparkline. Each call adds a value; width = how many\n"
     << "      values stay on screen. One history per label.\n"
     << "      With at= AND row=: waveform mode - draws one bar across the row\n"
     << "      (column = position in the bar) and clears at the start of each bar.\n";
  ss << ANSI_COLOR_WHITE << "  draw_array(arr, height, width, \"label\", at=, row=)\n"
     << COOL_COLOR_ORANGE << "      A whole array at once as a bar chart, e.g. spectrum().\n"
     << "      height: rows tall (default 1). width: total columns, shared\n"
     << "      between the values (default 2 per value).\n";
  ss << ANSI_COLOR_WHITE << "  draw_graph(arr, height, width, \"label\", at=, row=)\n"
     << COOL_COLOR_ORANGE << "      Same as draw_array, but a line through the values instead of bars -\n"
     << "      looks like the waveform. Drawn with braille dots for a finer line.\n";
  ss << ANSI_COLOR_WHITE << "  freqview(), freqview(gen), freqview(false)\n"
     << COOL_COLOR_ORANGE << "      Full-screen live spectrum of the whole mix, or one generator.\n"
     << "      80 columns, 30 Hz-16 kHz on a log scale, with peak markers.\n"
     << "      Esc or q closes it and puts the REPL back as it was.\n";
  ss << ANSI_COLOR_WHITE << "  log(val, ...)\n"
     << COOL_COLOR_ORANGE << "      Text at the end of the status bar, updated in place (log() clears).\n\n";

  ss << COOL_COLOR_GREEN << "  Options (all draw_ functions)\n";
  ss << ANSI_COLOR_WHITE << "  at=<tick>    " << COOL_COLOR_ORANGE << "- Draw at that tick in the bar, e.g. at = i * pp in a 16-step loop\n";
  ss << ANSI_COLOR_WHITE << "  row=<n>      " << COOL_COLOR_ORANGE << "- Pin to terminal row n (1 = top); output scrolls underneath\n";
  ss << ANSI_COLOR_WHITE << "               " << COOL_COLOR_ORANGE << "  draw_array uses rows n to n+height-1, so space stacked ones out\n";
  ss << ANSI_COLOR_WHITE << "  Ctrl-L       " << COOL_COLOR_ORANGE << "- Clear the screen but keep the pinned rows\n\n";

  ss << COOL_COLOR_GREEN << "  Examples\n";
  ss << ANSI_COLOR_WHITE
     << "  // live spectrum analyzer pinned at the top, redrawn every bar\n"
     << "  draw_array(spectrum(dx, 16), 8, 64, \"dx\", row = 1);\n\n"
     << "  // 16 values of a sine, drawn as one shape\n"
     << "  let wav = [];\n"
     << "  for (let i = 0; i < 16; i++) { push(wav, (sin(TWO_PI * i / 16) + 1) / 2); }\n"
     << "  draw_array(wav, 8, 64, \"sine\");    // as bars\n"
     << "  draw_graph(wav, 6, 64, \"sine\");    // as a line\n\n"
     << "  // ...or played out over the bar, one value per 16th\n"
     << "  for (let i = 0; i < 16; i++) { draw_plot(wav[i], 32, \"sine\", at = i * pp); }\n\n"
     << "  // a phasor as a waveform across row 2\n"
     << "  for (let i = 0; i < 3840; i++) {\n"
     << "    let sig = signal_from(ph);\n"
     << "    if (i % 48 == 0) { draw_plot(sig, 80, \"ph\", at = i, row = 2); }\n"
     << "  }\n\n";

  ss << COOL_COLOR_GREEN << "  See also\n";
  ss << ANSI_COLOR_WHITE << "  help spectrum   " << COOL_COLOR_ORANGE << "- frequency levels of a sound generator, as an array\n";
  ss << ANSI_COLOR_WHITE << "  help phasor     " << COOL_COLOR_ORANGE << "- phasor signals to visualize\n";
  ss << ANSI_COLOR_WHITE << "  websock(true)   " << COOL_COLOR_ORANGE << "- stream audio to the jsEQ browser analyzer/oscilloscope\n";
  ss << ANSI_COLOR_WHITE << "  jsEQ tabs       " << COOL_COLOR_ORANGE << "- '+ new soundgen viz': a panel for any running generator and its effects\n\n";

  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_fmsynth() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nFM SYNTH — 4-OPERATOR FM\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  let dx = fmsynth()            " << COOL_COLOR_ORANGE << "- Create 4-op FM synth\n";
  ss << ANSI_COLOR_WHITE << "  set dx:algo 0                 " << COOL_COLOR_ORANGE << "- Algorithm 0-7 (see algoz() for diagram)\n";
  ss << ANSI_COLOR_WHITE << "  rand(dx)                      " << COOL_COLOR_ORANGE << "- Random patch: pluck/keys/pad/bass/bell, built by FM rules\n";
  ss << ANSI_COLOR_WHITE << "  set dx:porta 50               " << COOL_COLOR_ORANGE << "- Glide time in ms (0=off)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:pitchrange 2           " << COOL_COLOR_ORANGE << "- Pitch bend range (semitones)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:legato 1               " << COOL_COLOR_ORANGE << "- Legato mode\n";
  ss << ANSI_COLOR_WHITE << "  set dx:vel2att 1              " << COOL_COLOR_ORANGE << "- Velocity controls attack\n";
  ss << ANSI_COLOR_WHITE << "  set dx:note2dec 1             " << COOL_COLOR_ORANGE << "- Note pitch controls decay\n";
  ss << COOL_COLOR_GREEN << "  Per-operator (N = 1-4):\n";
  ss << ANSI_COLOR_WHITE << "  set dx:oNwav 0                " << COOL_COLOR_ORANGE << "- Waveform: 0=sine 1-3=saw 4=tri 5=square 6=noise 7=pink\n";
  ss << ANSI_COLOR_WHITE << "  set dx:oNrat 1.0              " << COOL_COLOR_ORANGE << "- Frequency ratio (e.g. 0.5=sub, 4.7=bells)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:oNdet 0.0              " << COOL_COLOR_ORANGE << "- Fine detune (cents)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:oNsus 1                " << COOL_COLOR_ORANGE << "- Hold at sustain (0/1)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:opNfreq 440            " << COOL_COLOR_ORANGE << "- Override: fixed freq instead of ratio\n";
  ss << ANSI_COLOR_WHITE << "  set dx:op4fb 0               " << COOL_COLOR_ORANGE << "- Op4 self-feedback (0-70; op1-3 fb disabled)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:opNout 75              " << COOL_COLOR_ORANGE << "- Output level (0-99)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:eNatt 5                " << COOL_COLOR_ORANGE << "- Attack  (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:eNdec 200              " << COOL_COLOR_ORANGE << "- Decay   (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:eNsus 0.5              " << COOL_COLOR_ORANGE << "- Sustain (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:eNrel 300              " << COOL_COLOR_ORANGE << "- Release (ms)\n";
  ss << COOL_COLOR_GREEN << "  LFO (l1_*):\n";
  ss << ANSI_COLOR_WHITE << "  set dx:l1_wav 0               " << COOL_COLOR_ORANGE << "- 0=sine 1=saw up 2=saw down 3=tri 4=square 5=expo 6=s&h 7=quant s&h\n";
  ss << ANSI_COLOR_WHITE << "  set dx:l1_rate 2.0            " << COOL_COLOR_ORANGE << "- Rate (Hz)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:l1_int 0.5             " << COOL_COLOR_ORANGE << "- Depth (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set dx:l1_dest1 1             " << COOL_COLOR_ORANGE << "- Route to op1: 0=off 1=amp (tremolo) 2=vibrato; dest2-4 other ops\n";
  ss << ANSI_COLOR_WHITE << "                                " << COOL_COLOR_ORANGE << "  vibrato depth = l1_int x 2 semitones; set it on all ops to stay in tune\n\n";
  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_subsynth() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nSUBSYNTH — SUBTRACTIVE SYNTH\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << ANSI_COLOR_WHITE << "  let sb = subsynth()           " << COOL_COLOR_ORANGE << "- Create subtractive synth\n";
  ss << COOL_COLOR_GREEN << "  Oscillators (N = 1-4):\n";
  ss << ANSI_COLOR_WHITE << "  set sb:voice 0                " << COOL_COLOR_ORANGE << "- Osc waves: 0=saw3 1=sqr3 2=saw2sqr 3=tri2saw 4=tri2sqr 5=sin2sqr\n";
  ss << ANSI_COLOR_WHITE << "  set sb:oNamp 0.8              " << COOL_COLOR_ORANGE << "- Oscillator level (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:oNoct 0                " << COOL_COLOR_ORANGE << "- Same as octave: shifts all oscillators\n";
  ss << ANSI_COLOR_WHITE << "  set sb:oNsemi 0               " << COOL_COLOR_ORANGE << "- Semitone offset\n";
  ss << ANSI_COLOR_WHITE << "  set sb:detune 5               " << COOL_COLOR_ORANGE << "- Fine detune in cents (oNcents does nothing)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:pw 0.5                 " << COOL_COLOR_ORANGE << "- Pulse width for sq oscillators (1-99 %)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:subosc -12             " << COOL_COLOR_ORANGE << "- Sub oscillator level in dB (-96=off)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:noisedb -60            " << COOL_COLOR_ORANGE << "- Noise floor mix (dB, -96=off)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:detune 0.02            " << COOL_COLOR_ORANGE << "- Global oscillator spread (0=none)\n";
  ss << COOL_COLOR_GREEN << "  Global:\n";
  ss << ANSI_COLOR_WHITE << "  set sb:mono 1                 " << COOL_COLOR_ORANGE << "- Mono (1) or poly (0)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:hard_sync 1            " << COOL_COLOR_ORANGE << "- Hard sync osc2/3/4 to osc1\n";
  ss << ANSI_COLOR_WHITE << "  set sb:octave 0               " << COOL_COLOR_ORANGE << "- Master octave shift\n";
  ss << ANSI_COLOR_WHITE << "  set sb:porta 0.01             " << COOL_COLOR_ORANGE << "- Portamento rate\n";
  ss << ANSI_COLOR_WHITE << "  set sb:legato 1               " << COOL_COLOR_ORANGE << "- Legato mode\n";
  ss << COOL_COLOR_GREEN << "  Filter:\n";
  ss << ANSI_COLOR_WHITE << "  set sb:filter 0               " << COOL_COLOR_ORANGE << "- Type: 0=LPF 1=HPF 2=BPF 3=BSF\n";
  ss << ANSI_COLOR_WHITE << "  set sb:fc 2000                " << COOL_COLOR_ORANGE << "- Cutoff freq (Hz)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:fq 1.0                 " << COOL_COLOR_ORANGE << "- Resonance (1.0-10.0)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:sat 0                  " << COOL_COLOR_ORANGE << "- Filter saturation (0-100)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:kt 1                   " << COOL_COLOR_ORANGE << "- Key tracking (1=on)\n";
  ss << COOL_COLOR_GREEN << "  Envelopes:\n";
  ss << ANSI_COLOR_WHITE << "  set sb:eg1_attack 10          " << COOL_COLOR_ORANGE << "- EG1 attack  (ms) — usually routed to amp\n";
  ss << ANSI_COLOR_WHITE << "  set sb:eg1_decay 200          " << COOL_COLOR_ORANGE << "- EG1 decay   (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:eg1_sus 0.7            " << COOL_COLOR_ORANGE << "- EG1 sustain (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:eg1_release 300        " << COOL_COLOR_ORANGE << "- EG1 release (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:eg1_dca_en 1           " << COOL_COLOR_ORANGE << "- Route EG1 to amp\n";
  ss << ANSI_COLOR_WHITE << "  set sb:eg1_filter_en 1        " << COOL_COLOR_ORANGE << "- Route EG1 to filter\n";
  ss << ANSI_COLOR_WHITE << "  set sb:eg1_filter_int 0.5     " << COOL_COLOR_ORANGE << "- EG1 → filter intensity\n";
  ss << ANSI_COLOR_WHITE << "  set sb:eg2_attack 5           " << COOL_COLOR_ORANGE << "- EG2 (same params, eg2_*)\n";
  ss << COOL_COLOR_GREEN << "  LFOs (l1_* / l2_*):\n";
  ss << ANSI_COLOR_WHITE << "  set sb:l1wave 0               " << COOL_COLOR_ORANGE << "- Waveform: 0=sine 1=tri 2=saw 3=sq\n";
  ss << ANSI_COLOR_WHITE << "  set sb:l1rate 2.0             " << COOL_COLOR_ORANGE << "- Rate (Hz)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:l1amp 0.5              " << COOL_COLOR_ORANGE << "- Depth\n";
  ss << ANSI_COLOR_WHITE << "  set sb:l1_filter_en 1         " << COOL_COLOR_ORANGE << "- Route LFO1 to filter\n";
  ss << ANSI_COLOR_WHITE << "  set sb:l1_osc_en 1            " << COOL_COLOR_ORANGE << "- Route LFO1 to pitch\n";
  ss << ANSI_COLOR_WHITE << "  set sb:l1_amp_en 1            " << COOL_COLOR_ORANGE << "- Route LFO1 to amp (tremolo)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:l1_pan_en 1            " << COOL_COLOR_ORANGE << "- Route LFO1 to pan (auto-pan)\n";
  ss << ANSI_COLOR_WHITE << "  set sb:l1_filter_int 0.5      " << COOL_COLOR_ORANGE << "- LFO1 → filter intensity (l2_* for LFO2)\n\n";
  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_fx() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nEFFECTS — add_fx(gen, \"name\")  then  set gen:fx0:param val\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:active 0         " << COOL_COLOR_ORANGE << "- Turn an effect off (1 = on)\n";
  ss << ANSI_COLOR_WHITE << "  jsEQ soundgen viz tab      " << COOL_COLOR_ORANGE << "- every effect's on/off and params, live\n\n";

  ss << COOL_COLOR_GREEN << "  distort — clipping / saturation\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:threshold 0.5    " << COOL_COLOR_ORANGE << "- Clip threshold (0.01-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:drive 2.0        " << COOL_COLOR_ORANGE << "- Pre-gain drive (1-10)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:mode 0           " << COOL_COLOR_ORANGE << "- 0=hard clip 1=soft clip 2=tube 3=foldback\n\n";

  ss << COOL_COLOR_GREEN << "  lofi — bit crusher / sample-rate reducer\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:bitdepth 8          " << COOL_COLOR_ORANGE << "- Bit depth (1-16)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:sample_hold_freq 0.5 " << COOL_COLOR_ORANGE << "- Sample-and-hold rate (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:destruct 0.5        " << COOL_COLOR_ORANGE << "- Destruction amount (0.0-1.0)\n\n";

  ss << COOL_COLOR_GREEN << "  reverb — Schroeder reverb\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:predelayms 20    " << COOL_COLOR_ORANGE << "- Pre-delay (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:reverbtime 1500  " << COOL_COLOR_ORANGE << "- Decay time (ms, 0-5000)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:wetmx 50         " << COOL_COLOR_ORANGE << "- Wet mix (0-100 %)\n\n";

  ss << COOL_COLOR_GREEN << "  diffuser — all-pass diffusion reverb\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:wet 0.5          " << COOL_COLOR_ORANGE << "- Wet mix\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:wet_gain 0.8     " << COOL_COLOR_ORANGE << "- Wet gain\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:sz 0.9           " << COOL_COLOR_ORANGE << "- Room size (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:fb 0.6           " << COOL_COLOR_ORANGE << "- Feedback (0.0-0.9)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:uni 0            " << COOL_COLOR_ORANGE << "- 0=stereo 1=mono\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:dif1 0.5         " << COOL_COLOR_ORANGE << "- Diffusion stage 1-4 (dif1-dif4)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:inert1 0.5       " << COOL_COLOR_ORANGE << "- Inertia 1-4 (inert1-inert4)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:reset 1          " << COOL_COLOR_ORANGE << "- Reset diffuser state\n\n";

  ss << COOL_COLOR_GREEN << "  delay — stereo tape delay\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:ms 375           " << COOL_COLOR_ORANGE << "- Delay time (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:fb 40            " << COOL_COLOR_ORANGE << "- Feedback % (-100 to 100)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:rat 0.5          " << COOL_COLOR_ORANGE << "- L/R ratio for stereo spread\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:mx 0.5           " << COOL_COLOR_ORANGE << "- Wet mix\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:sync 1           " << COOL_COLOR_ORANGE << "- Sync to tempo (1=on)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:sync_len 2       " << COOL_COLOR_ORANGE << "- Sync note: 0=off 1=1/4 2=1/8 3=1/16\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:mode 0           " << COOL_COLOR_ORANGE << "- 0=normal 1=tap1 2=tap2 3=pingpong\n\n";

  ss << COOL_COLOR_GREEN << "  moddelay — chorus/flanger/phaser\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:type 0           " << COOL_COLOR_ORANGE << "- 0=flanger 1=chorus 2=vibrato\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:rate 0.5         " << COOL_COLOR_ORANGE << "- LFO rate (Hz)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:depth 50         " << COOL_COLOR_ORANGE << "- Modulation depth (0-100 %)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:fb 0.3           " << COOL_COLOR_ORANGE << "- Feedback\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:mix 50           " << COOL_COLOR_ORANGE << "- Wet mix (0-100 %)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:offset 0.0       " << COOL_COLOR_ORANGE << "- Chorus delay offset (0-30 ms)\n\n";

  ss << COOL_COLOR_GREEN << "  transverb — pitch-shifting delay (two heads)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:speed1 1.0       " << COOL_COLOR_ORANGE << "- Head 1 read speed (1=unity, 0.5=octave down)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:speed2 1.5       " << COOL_COLOR_ORANGE << "- Head 2 read speed\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:mix1 0.5         " << COOL_COLOR_ORANGE << "- Head 1 wet mix\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:mix2 0.3         " << COOL_COLOR_ORANGE << "- Head 2 wet mix\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:dry 0.7          " << COOL_COLOR_ORANGE << "- Dry level\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:fb1 0.2          " << COOL_COLOR_ORANGE << "- Head 1 feedback\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:fb2 0.2          " << COOL_COLOR_ORANGE << "- Head 2 feedback\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:dist1 0.0        " << COOL_COLOR_ORANGE << "- Head 1 distortion\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:buffer_size 0.5  " << COOL_COLOR_ORANGE << "- Buffer size (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:freeze 1         " << COOL_COLOR_ORANGE << "- Freeze buffer\n\n";

  ss << COOL_COLOR_GREEN << "  resonator (or comb) — comb filter tuned to a note; input rings at that pitch\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:note 57          " << COOL_COLOR_ORANGE << "- MIDI note to ring at (fractional ok)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:decay 1.0        " << COOL_COLOR_ORANGE << "- Ring time in seconds (0.01-30)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:damp 0.2         " << COOL_COLOR_ORANGE << "- 0=bright/metallic 1=dark/muted\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:mx 0.5           " << COOL_COLOR_ORANGE << "- Wet mix (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:glide 5          " << COOL_COLOR_ORANGE << "- ms to slide to a new note\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:spread 0         " << COOL_COLOR_ORANGE << "- Right channel detune in cents (stereo width)\n\n";

  ss << COOL_COLOR_GREEN << "  compressor — dynamics processor\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:threshold -12    " << COOL_COLOR_ORANGE << "- Threshold (dB)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:ratio 4          " << COOL_COLOR_ORANGE << "- Compression ratio (e.g. 4=4:1)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:attackms 5       " << COOL_COLOR_ORANGE << "- Attack (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:releasems 100    " << COOL_COLOR_ORANGE << "- Release (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:inputgain 0      " << COOL_COLOR_ORANGE << "- Input gain (dB)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:outputgain 0     " << COOL_COLOR_ORANGE << "- Output makeup gain (dB)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:kneewidth 3      " << COOL_COLOR_ORANGE << "- Knee width (dB)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:lookahead 0      " << COOL_COLOR_ORANGE << "- Lookahead (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:stereolink 1     " << COOL_COLOR_ORANGE << "- Stereo link\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:type 0           " << COOL_COLOR_ORANGE << "- 0=compressor 1=limiter 2=expander 3=gate\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:extsource gen    " << COOL_COLOR_ORANGE << "- Sidechain source (use add_fx(g,\"sidechain\",src) syntax)\n\n";

  ss << COOL_COLOR_GREEN << "  sculptor — waveform sculptor (spectral reshaping)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:wsize 2048       " << COOL_COLOR_ORANGE << "- Window size (samples, power of 2)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:landmarks 0      " << COOL_COLOR_ORANGE << "- 0=extremes+crossings 1=span 2=slope 3=frequency 4=random\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:lparam 0.5       " << COOL_COLOR_ORANGE << "- Landmark parameter\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:interp 0         " << COOL_COLOR_ORANGE << "- 0=polygon 1=wrongygon 2=sing 3=reversi 4=smoothie 5=pulse\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:wet 0.8          " << COOL_COLOR_ORANGE << "- Wet mix\n\n";

  ss << COOL_COLOR_GREEN << "  gran — live granular processor\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:wet 0.5          " << COOL_COLOR_ORANGE << "- Wet mix\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:grains_per_sec 15 " << COOL_COLOR_ORANGE << "- Grain density\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:grain_dur_ms 80  " << COOL_COLOR_ORANGE << "- Grain duration (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:grain_overlap 0.2 " << COOL_COLOR_ORANGE << "- Overlap (0.0-0.9)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:grain_spray_ms 10 " << COOL_COLOR_ORANGE << "- Position spray (ms)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:grain_env 1      " << COOL_COLOR_ORANGE << "- Envelope: 0=Tukey 1=Hann\n\n";

  ss << COOL_COLOR_GREEN << "  djeq — DJ-style 2-band EQ\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:lo 80            " << COOL_COLOR_ORANGE << "- HPF cutoff (Hz) — bass cut (80=open)\n";
  ss << ANSI_COLOR_WHITE << "  set g:fx0:hi 18000         " << COOL_COLOR_ORANGE << "- LPF cutoff (Hz) — treble cut (18000=open)\n\n";

  ss << ANSI_COLOR_RESET;
  return ss.str();
}

// ─── midi ─────────────────────────────────────────────────────────────────────

static std::string help_midi() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nMIDI\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";

  ss << COOL_COLOR_GREEN << "SETUP\n";
  ss << ANSI_COLOR_WHITE << "  midi_init()           " << COOL_COLOR_ORANGE << "- Open MIDI device (call once at startup)\n";
  ss << ANSI_COLOR_WHITE << "  midi_assign(gen)      " << COOL_COLOR_ORANGE << "- Route incoming MIDI note-on/off to generator\n";
  ss << ANSI_COLOR_WHITE << "  midi_print()          " << COOL_COLOR_ORANGE << "- Toggle printing of all incoming MIDI events\n\n";

  ss << COOL_COLOR_GREEN << "CC MAPPING\n";
  ss << ANSI_COLOR_WHITE << "  midi_map(cc, param)   " << COOL_COLOR_ORANGE << "- Bind MIDI CC number to a parameter name\n";
  ss << ANSI_COLOR_WHITE << "    e.g. midi_map(74, \"cutoff\")  " << COOL_COLOR_ORANGE << "- CC74 controls cutoff\n";
  ss << ANSI_COLOR_WHITE << "  midi_map()            " << COOL_COLOR_ORANGE << "- (no args) dump current CC→param mappings\n\n";

  ss << COOL_COLOR_GREEN << "RECORDING\n";
  ss << ANSI_COLOR_WHITE << "  midi_bars(n)          " << COOL_COLOR_ORANGE << "- Set recording length in bars (default 2)\n";
  ss << ANSI_COLOR_WHITE << "  midi_rec()            " << COOL_COLOR_ORANGE << "- Toggle recording; also auto-enables loop\n";
  ss << ANSI_COLOR_WHITE << "  midi_stop()           " << COOL_COLOR_ORANGE << "- Stop MIDI playback\n";
  ss << ANSI_COLOR_WHITE << "  midi_loop()           " << COOL_COLOR_ORANGE << "- Toggle looped playback of recording\n";
  ss << ANSI_COLOR_WHITE << "  midi_reset()          " << COOL_COLOR_ORANGE << "- Clear the recording buffer\n";
  ss << COOL_COLOR_GREEN << "  Keyboard shortcuts (in REC mode):\n";
  ss << ANSI_COLOR_WHITE << "  SPACE                 " << COOL_COLOR_ORANGE << "- Toggle recording on/off (⏺ REC> when active)\n";
  ss << ANSI_COLOR_WHITE << "  ` or ESC              " << COOL_COLOR_ORANGE << "- Exit record/loop mode, return to normal prompt\n\n";

  ss << COOL_COLOR_GREEN << "QUANTIZE\n";
  ss << ANSI_COLOR_WHITE << "  midi_quantize(n)      " << COOL_COLOR_ORANGE << "- Snap recording to n subdivisions/bar (default 16)\n";
  ss << ANSI_COLOR_WHITE << "  midi_fix(midi)        " << COOL_COLOR_ORANGE << "- Hard-snap MidiArray events to 8th-note grid\n\n";

  ss << COOL_COLOR_GREEN << "DATA / EXPORT\n";
  ss << ANSI_COLOR_WHITE << "  midi_dump()           " << COOL_COLOR_ORANGE << "- Return full recording buffer (all bars) as MidiArray\n";
  ss << ANSI_COLOR_WHITE << "  midi2array(midi)      " << COOL_COLOR_ORANGE << "- Convert to [notes_arrs, durs_arrs], one array per bar\n";
  ss << COOL_COLOR_ORANGE << "    // returns [[notes_bar0, notes_bar1, ...], [durs_bar0, durs_bar1, ...]]\n";
  ss << COOL_COLOR_ORANGE << "    // notes_barN = 16-element array of MIDI note numbers (0=rest)\n";
  ss << COOL_COLOR_ORANGE << "    // durs_barN  = 16-element array of durations in MIDI ticks\n";
  ss << ANSI_COLOR_WHITE << "  midi_at(midi, bar)    " << COOL_COLOR_ORANGE << "- Get MIDI note number at bar index (0-based)\n\n";

  ss << COOL_COLOR_GREEN << "CONVERSION UTILS\n";
  ss << ANSI_COLOR_WHITE << "  midi2note(num)        " << COOL_COLOR_ORANGE << "- MIDI number → note name string (e.g. 60 → \"C4\")\n";
  ss << ANSI_COLOR_WHITE << "  midi2freq(num)        " << COOL_COLOR_ORANGE << "- MIDI number → frequency in Hz\n";
  ss << ANSI_COLOR_WHITE << "  freq2midi(freq)       " << COOL_COLOR_ORANGE << "- Frequency → nearest MIDI number\n";
  ss << ANSI_COLOR_WHITE << "  midi_ref()            " << COOL_COLOR_ORANGE << "- Print full note-name to MIDI number table\n\n";

  ss << COOL_COLOR_GREEN << "NOTE SCHEDULING\n";
  ss << ANSI_COLOR_WHITE
     << "  note_on(gen, note, vel=128, dur=240)\n"
     << "  note_on_at(gen, note, time, vel=128, dur=240)\n"
     << "  note_off(gen, note)\n"
     << "  note_off_at(gen, note, time)\n\n";
  ss << COOL_COLOR_ORANGE
     << "  gen   " << ANSI_COLOR_WHITE << "- any SoundGenerator (dx, sub, loop ...)\n"
     << COOL_COLOR_ORANGE
     << "  note  " << ANSI_COLOR_WHITE << "- MIDI note number (0-127), or array for chords: [60,64,67]\n"
     << COOL_COLOR_ORANGE
     << "  time  " << ANSI_COLOR_WHITE << "- position in midi ticks within the current bar (0-3839)\n"
     << "          bar=3840 ticks, beat=960, 8th=480, 16th=240, 32nd=120\n"
     << COOL_COLOR_ORANGE
     << "  vel=  " << ANSI_COLOR_WHITE << "- velocity 0-128 (default 128 = full)\n"
     << COOL_COLOR_ORANGE
     << "  dur=  " << ANSI_COLOR_WHITE << "- note duration in ticks (default 240 = one 16th)\n\n";
  ss << ANSI_COLOR_WHITE
     << "  note_on fires immediately; note_on_at schedules to a tick position\n"
     << "  inside run() / loop closures, time is usually i * pp where pp=240.\n"
     << "  note is auto-released after dur ticks — no need for manual note_off\n"
     << "  unless you want to cut a note short.\n\n";
  ss << COOL_COLOR_GREEN << "  Examples\n";
  ss << COOL_COLOR_ORANGE
     << "  note_on(dx, 60)                        // C4, full vel, 1/16th dur\n"
     << "  note_on(dx, 60, vel=80, dur=480)       // softer, held for an 8th\n"
     << "  note_on(dx, [60,64,67])                // C major chord\n"
     << "  note_on_at(dx, 60, 0)                  // beat 1\n"
     << "  note_on_at(dx, 64, 480)                // beat 1 + 8th (off-beat)\n"
     << "  note_on_at(dx, 67, i*240, dur=120)     // 16th grid, 32nd duration\n"
     << "  note_on_at(dx, 60, i*240+24, dur=10)   // 55% swing offset on odd steps\n\n";

  ss << COOL_COLOR_GREEN << "TYPICAL WORKFLOW\n";
  ss << COOL_COLOR_ORANGE
     << "  midi_init()                      // connect device\n"
     << "  let dx = fmsynth()\n"
     << "  midi_assign(dx)                  // play dx from keyboard\n"
     << "  midi_bars(2)                     // record 2 bars (default)\n"
     << "  midi_rec()                       // start recording (loop auto-enables)\n"
     << "  // play something...             // SPACE toggles rec, ` / ESC to exit\n"
     << "  midi_quantize(16)                // snap to 16th notes\n"
     << "  let m = midi_dump()              // grab all bars as MidiArray\n"
     << "  let arr = midi2array(m)          // [notes_arrays, durs_arrays]\n"
     << "  let bar0_notes = arr[0][0]       // 16-step notes for bar 0\n"
     << "  let bar0_durs  = arr[1][0]       // 16-step durations for bar 0\n\n";

  ss << ANSI_COLOR_RESET;
  return ss.str();
}

// ─── overview ────────────────────────────────────────────────────────────────

static std::string help_overview() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\n=== SoundB0ard Help ===\n\n" << ANSI_COLOR_RESET;

  ss << COOL_COLOR_GREEN << "Commands:\n";
  ss << ANSI_COLOR_WHITE << "  help <command>    " << COOL_COLOR_ORANGE << "- usage, arguments and example, e.g. help sched\n";
  ss << ANSI_COLOR_WHITE << "  help commands     " << COOL_COLOR_ORANGE << "- list every command by category\n\n";

  ss << COOL_COLOR_GREEN << "Topics:\n";
  ss << ANSI_COLOR_WHITE << "  help functions    " << COOL_COLOR_ORANGE << "- arrays, math, random/generative, music theory, built-ins\n";
  ss << ANSI_COLOR_WHITE << "  help generators   " << COOL_COLOR_ORANGE << "- all sound generators + links to detailed help\n";
  ss << ANSI_COLOR_WHITE << "  help fmsynth      " << COOL_COLOR_ORANGE << "- 4-op FM synth params in full\n";
  ss << ANSI_COLOR_WHITE << "  help subsynth     " << COOL_COLOR_ORANGE << "- subtractive synth params in full\n";
  ss << ANSI_COLOR_WHITE << "  help drumsynth    " << COOL_COLOR_ORANGE << "- drumsynth: kick, snare, hi-hat, clap advanced params\n";
  ss << ANSI_COLOR_WHITE << "  help wavsynth     " << COOL_COLOR_ORANGE << "- wavetable/sample synth params\n";
  ss << ANSI_COLOR_WHITE << "  help looper       " << COOL_COLOR_ORANGE << "- granular looper: grains, FX, multi-buffer, shhh, xfader\n";
  ss << ANSI_COLOR_WHITE << "  help cloud        " << COOL_COLOR_ORANGE << "- grain cloud: playhead, note-pitched grains, sync, position LFO\n";
  ss << ANSI_COLOR_WHITE << "  help fx           " << COOL_COLOR_ORANGE << "- distort lofi reverb diffuser delay moddelay\n";
  ss << ANSI_COLOR_WHITE << "                      " << COOL_COLOR_ORANGE << "  transverb compressor sculptor gran djeq resonator\n";
  ss << ANSI_COLOR_WHITE << "  help midi         " << COOL_COLOR_ORANGE << "- MIDI: init, assign, record, quantize, CC map, conversion\n";
  ss << ANSI_COLOR_WHITE << "  help mixer        " << COOL_COLOR_ORANGE << "- routing, xfader, scheduling, global sends\n";
  ss << ANSI_COLOR_WHITE << "  help xfader       " << COOL_COLOR_ORANGE << "- crossfader: put generators on each side, fade between them\n";
  ss << ANSI_COLOR_WHITE << "  help phasor       " << COOL_COLOR_ORANGE << "- phasor signals, factory functions\n";
  ss << ANSI_COLOR_WHITE << "  help viz          " << COOL_COLOR_ORANGE << "- draw_bar, draw_plot, draw_array, draw_graph, freqview, log\n\n";

  ss << COOL_COLOR_GREEN << "Quick Start:\n";
  ss << ANSI_COLOR_WHITE << "  let d = drumsynth();          " << COOL_COLOR_ORANGE << "// drum machine\n";
  ss << ANSI_COLOR_WHITE << "  load_preset(d, \"TR808\");      " << COOL_COLOR_ORANGE << "// load preset\n";
  ss << ANSI_COLOR_WHITE << "  note_on(d, 0);                " << COOL_COLOR_ORANGE << "// trigger kick\n";
  ss << ANSI_COLOR_WHITE << "  let lp = loop(myfile.wav);    " << COOL_COLOR_ORANGE << "// granular looper\n";
  ss << ANSI_COLOR_WHITE << "  let dx = fmsynth();           " << COOL_COLOR_ORANGE << "// FM synth\n";
  ss << ANSI_COLOR_WHITE << "  add_fx(dx, \"reverb\");         " << COOL_COLOR_ORANGE << "// add effect\n";
  ss << ANSI_COLOR_WHITE << "  set dx:o2rat 4.7;             " << COOL_COLOR_ORANGE << "// set parameter\n";
  ss << ANSI_COLOR_WHITE << "  info dx;                      " << COOL_COLOR_ORANGE << "// show all params\n\n";

  ss << COOL_COLOR_GREEN << "Effects (add_fx):\n";
  ss << ANSI_COLOR_WHITE << "  distort  lofi  sculptor  diffuser  reverb  delay  moddelay  compressor  djeq  resonator\n\n";

  ss << COOL_COLOR_GREEN << "Commands:\n";
  ss << ANSI_COLOR_WHITE << "  bpm <tempo>    ps    ls    funcz()\n";
  ss << ANSI_COLOR_WHITE << "  vol <gen> <v>  pan <gen> <v>  solo(gen)  unsolo()\n";
  ss << ANSI_COLOR_WHITE << "  p10 # comp_name;   " << COOL_COLOR_ORANGE << "- Assign computation to process\n";
  ss << ANSI_COLOR_WHITE << "  monitor(\"file.sb\")  " << COOL_COLOR_ORANGE << "- Live-reload script\n\n";

  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_xfader() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nCROSSFADER (xfader)\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << "A DJ-style crossfader in the mixer. Put sound generators on its left\n"
     << "and right sides, then move the fader between them. Generators on\n"
     << "neither side aren't affected.\n\n";
  ss << COOL_COLOR_GREEN << "  1. Put generators on a side (0 = left, 1 = right)\n";
  ss << ANSI_COLOR_WHITE << "  xassign(0, dx)                  " << COOL_COLOR_ORANGE << "- dx on the left\n";
  ss << ANSI_COLOR_WHITE << "  xassign(1, [lp, sbdrum])        " << COOL_COLOR_ORANGE << "- several at once on the right\n";
  ss << ANSI_COLOR_WHITE << "  xremove(1, sbdrum)              " << COOL_COLOR_ORANGE << "- take one off a side\n";
  ss << ANSI_COLOR_WHITE << "  xclear()                        " << COOL_COLOR_ORANGE << "- take everything off\n";
  ss << ANSI_COLOR_WHITE << "                                  " << COOL_COLOR_ORANGE << "  A generator is on one side at most\n\n";
  ss << COOL_COLOR_GREEN << "  2. Move the fader\n";
  ss << ANSI_COLOR_WHITE << "  xfade(1)                        " << COOL_COLOR_ORANGE << "- Fade all the way right (0 = left)\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:xfader:xpos 0         " << COOL_COLOR_ORANGE << "- Fade to any position: -1 left, 0 centre, 1 right\n";
  ss << ANSI_COLOR_WHITE << "  set mixer:xfader:fade_tics 3840 " << COOL_COLOR_ORANGE << "- How long each fade takes, in ticks (3840 = a bar)\n";
  ss << ANSI_COLOR_WHITE << "                                  " << COOL_COLOR_ORANGE << "  Default 1 tick: fades are nearly instant\n";
  ss << ANSI_COLOR_WHITE << "  xfade(0, at=3840 * 4)           " << COOL_COLOR_ORANGE << "- Schedule: all of these take at=\n\n";
  ss << COOL_COLOR_GREEN << "  How it sounds\n";
  ss << ANSI_COLOR_WHITE << "  The fader starts in the centre, where both sides play at about 70%.\n";
  ss << ANSI_COLOR_WHITE << "  It's constant power (cos/sin), so a fade doesn't dip in the middle.\n\n";
  ss << COOL_COLOR_GREEN << "  Seeing it\n";
  ss << ANSI_COLOR_WHITE << "  ps shows:  xfader [ dx ] <-------I-------> [ lp sbdrum ] xpos: 0 fade_tics:3840\n\n";
  ss << COOL_COLOR_GREEN << "  Example\n";
  ss << ANSI_COLOR_WHITE
     << "  xassign(0, dx); xassign(1, lp);\n"
     << "  set mixer:xfader:fade_tics 7680;       // two-bar fades\n"
     << "  xfade(1);                              // dx out, lp in\n"
     << "  xfade(0, at=3840 * 8);                 // and back, 8 bars from now\n\n";
  ss << COOL_COLOR_GREEN << "  See also\n";
  ss << ANSI_COLOR_WHITE << "  help xfade, help xassign, help xremove, help xclear\n";
  ss << ANSI_COLOR_WHITE << "  help looper       " << COOL_COLOR_ORANGE << "- the looper's own buffer xfader (set x:xfl / x:xfr)\n\n";
  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_cloud() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nGRAIN CLOUD\n"
     << ANSI_COLOR_WHITE << "------------------------------------------------------------------------\n";
  ss << "A playable granular instrument. Grains fire from a playhead in the\n"
     << "sample; each new grain takes the next pitch from the held notes.\n"
     << "Dense overlapping grains = chord/pad. Sparse short grains = arpeggio.\n"
     << "Long grains = layered sampler. Silent until notes play (or drone 1).\n\n";
  ss << COOL_COLOR_GREEN << "  Create & play\n";
  ss << ANSI_COLOR_WHITE << "  let c = cloud(drones/deepdrone.aiff) " << COOL_COLOR_ORANGE << "- Load sample\n";
  ss << ANSI_COLOR_WHITE << "  note_on(c, [60, 63, 67], dur=4000) " << COOL_COLOR_ORANGE << "- Notes set grain pitches\n\n";
  ss << COOL_COLOR_GREEN << "  Playhead\n";
  ss << ANSI_COLOR_WHITE << "  set c:pos 35             " << COOL_COLOR_ORANGE << "- Playhead position, 0-100% of sample\n";
  ss << ANSI_COLOR_WHITE << "  set c:scan 0             " << COOL_COLOR_ORANGE << "- Playhead drift: 1=real-time, 0.1=slow, -1=backwards\n";
  ss << ANSI_COLOR_WHITE << "  set c:spray 0            " << COOL_COLOR_ORANGE << "- Random start offset, ms\n\n";
  ss << COOL_COLOR_GREEN << "  Grains\n";
  ss << ANSI_COLOR_WHITE << "  set c:rate 20            " << COOL_COLOR_ORANGE << "- Grains per second (free mode)\n";
  ss << ANSI_COLOR_WHITE << "  set c:sync 0             " << COOL_COLOR_ORANGE << "- Grains per bar on the tempo grid (16, 12, 8...); 0=free\n";
  ss << ANSI_COLOR_WHITE << "  set c:grain_ms 100       " << COOL_COLOR_ORANGE << "- Grain length, ms (independent of rate)\n";
  ss << ANSI_COLOR_WHITE << "  set c:grain_env 1        " << COOL_COLOR_ORANGE << "- Envelope: 0=Tukey 1=Hann (default)\n";
  ss << ANSI_COLOR_WHITE << "  set c:grain_attack 0.5   " << COOL_COLOR_ORANGE << "- Envelope peak: 0.05=percussive, 0.5=symmetric\n";
  ss << ANSI_COLOR_WHITE << "  set c:grain_ramp 0.2     " << COOL_COLOR_ORANGE << "- Tukey ramp fraction (0-0.5)\n";
  ss << ANSI_COLOR_WHITE << "  set c:gain 1             " << COOL_COLOR_ORANGE << "- Sample gain; distortion 0-1 soft-clips grains\n\n";
  ss << COOL_COLOR_GREEN << "  Pitch & notes\n";
  ss << ANSI_COLOR_WHITE << "  set c:root 45            " << COOL_COLOR_ORANGE << "- MIDI note that plays the sample's own pitch\n";
  ss << ANSI_COLOR_WHITE << "                           " << COOL_COLOR_ORANGE << "  Guessed from each sample on load (see info c); else C4\n";
  ss << ANSI_COLOR_WHITE << "  set c:root -1            " << COOL_COLOR_ORANGE << "- Back to the guessed root\n";
  ss << ANSI_COLOR_WHITE << "  set c:pitch 1            " << COOL_COLOR_ORANGE << "- Global ratio, -4..4; negative = grains play backwards\n";
  ss << ANSI_COLOR_WHITE << "  set c:arp 0              " << COOL_COLOR_ORANGE << "- Note order: 0=as played 1=up 2=down 3=random\n";
  ss << ANSI_COLOR_WHITE << "  set c:hold 1             " << COOL_COLOR_ORANGE << "- Latch notes after note off (hold 0 releases)\n";
  ss << ANSI_COLOR_WHITE << "  set c:clear 1            " << COOL_COLOR_ORANGE << "- Release all notes\n";
  ss << ANSI_COLOR_WHITE << "  set c:drone 1            " << COOL_COLOR_ORANGE << "- No notes held: play each sample at its own pitch\n";
  ss << ANSI_COLOR_WHITE << "  set c:attack 10          " << COOL_COLOR_ORANGE << "- Per-note attack, ms\n";
  ss << ANSI_COLOR_WHITE << "  set c:release 300        " << COOL_COLOR_ORANGE << "- Per-note release, ms\n\n";
  ss << COOL_COLOR_GREEN << "  Two samples (like SpaceCraft's two engines)\n";
  ss << ANSI_COLOR_WHITE << "  add_buf(c, \"drones/airPal.aiff\") " << COOL_COLOR_ORANGE << "- Load a second sample (max 2)\n";
  ss << ANSI_COLOR_WHITE << "  set c:xfade 0.5          " << COOL_COLOR_ORANGE << "- Blend: 0=buf[0] only, 1=buf[1] only\n";
  ss << ANSI_COLOR_WHITE << "  set c:xmode 0            " << COOL_COLOR_ORANGE << "- 0=mix (grain from each) 1=scatter (each grain picks one)\n";
  ss << ANSI_COLOR_WHITE << "  set c:buf[1]:pos 60      " << COOL_COLOR_ORANGE << "- Per-sample: pos scan tune root gain distortion\n";
  ss << ANSI_COLOR_WHITE << "  set c:buf[1]:root 50     " << COOL_COLOR_ORANGE << "- Each sample has its own root: notes play both in key\n";
  ss << ANSI_COLOR_WHITE << "  set c:buf[1]:tune -12    " << COOL_COLOR_ORANGE << "- Semitones (fractions = fine tune)\n";
  ss << ANSI_COLOR_WHITE << "  set c:pos 30             " << COOL_COLOR_ORANGE << "- Without buf[N], applies to both samples\n\n";
  ss << COOL_COLOR_GREEN << "  Position LFO (tempo-synced)\n";
  ss << ANSI_COLOR_WHITE << "  set c:lfo_depth 10       " << COOL_COLOR_ORANGE << "- Max offset from playhead, % of sample (0=off)\n";
  ss << ANSI_COLOR_WHITE << "  set c:lfo_rate 0.25      " << COOL_COLOR_ORANGE << "- Cycles per bar (0.25 = one sweep every 4 bars)\n";
  ss << ANSI_COLOR_WHITE << "  set c:lfo_shape 0        " << COOL_COLOR_ORANGE << "- 0=sine 1=triangle 2=saw\n\n";
  ss << COOL_COLOR_GREEN << "  Graphical control\n";
  ss << ANSI_COLOR_WHITE << "  jsEQ: + new soundgen viz " << COOL_COLOR_ORANGE << "- pick c: waveforms, live grains, XY pads, keyboard\n\n";
  ss << COOL_COLOR_GREEN << "  Regions to try\n";
  ss << ANSI_COLOR_WHITE << "  rate 80  grain_ms 200    " << COOL_COLOR_ORANGE << "- Smooth pad: held notes become a chord\n";
  ss << ANSI_COLOR_WHITE << "  sync 16  grain_ms 60     " << COOL_COLOR_ORANGE << "- Arp: notes step on 16ths (add grain_attack 0.05)\n";
  ss << ANSI_COLOR_WHITE << "  rate 2   grain_ms 2000   " << COOL_COLOR_ORANGE << "- Layering: long overlapping sample slices\n\n";
  ss << ANSI_COLOR_RESET;
  return ss.str();
}

static std::string help_imagesounder() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nIMAGE SOUNDER\n"
     << ANSI_COLOR_WHITE
     << "------------------------------------------------------------------------\n";
  ss << "Treats a PNG image as a spectrogram: columns play left-to-right,\n"
     << "rows map to frequency bins (log scale), pixel brightness = amplitude.\n\n";
  ss << COOL_COLOR_GREEN << "  Create\n";
  ss << ANSI_COLOR_WHITE << "  let img = imagesounder(\"/path/to/file.png\")  "
     << COOL_COLOR_ORANGE << "- load PNG and start playing\n\n";
  ss << COOL_COLOR_GREEN << "  Parameters (set img:param val)\n";
  ss << ANSI_COLOR_WHITE << "  set img:speed 512   " << COOL_COLOR_ORANGE
     << "- samples per column (lower=faster, default 512)\n";
  ss << ANSI_COLOR_WHITE << "  set img:lo    80    " << COOL_COLOR_ORANGE
     << "- low frequency in Hz (default 80)\n";
  ss << ANSI_COLOR_WHITE << "  set img:hi    8000  " << COOL_COLOR_ORANGE
     << "- high frequency in Hz (default 8000)\n";
  ss << ANSI_COLOR_WHITE << "  set img:gain  0.3   " << COOL_COLOR_ORANGE
     << "- output level multiplier (default 0.3)\n\n";
  ss << COOL_COLOR_GREEN << "  Volume / pan\n";
  ss << ANSI_COLOR_WHITE << "  vol img 0.8         " << COOL_COLOR_ORANGE
     << "- master volume (0.0-1.0)\n";
  ss << ANSI_COLOR_WHITE << "  pan img -0.3        " << COOL_COLOR_ORANGE
     << "- stereo pan (-1=L, 0=C, 1=R)\n\n";
  ss << COOL_COLOR_GREEN << "  Tips\n";
  ss << ANSI_COLOR_WHITE
     << "  - Each column is RMS-normalised so sparse and dense cols play equally loud\n"
     << "  - Frequency mapping is logarithmic (equal octave spacing per row)\n"
     << "  - Sierpinski triangle:  (x & y) == 0   — self-similar descending tones\n"
     << "  - XOR stripes:          (x ^ y) % N == 0 — shifting chord clusters\n"
     << "  - Image loops continuously; position shown as col:N/W in ps\n\n";
  ss << ANSI_COLOR_RESET;
  return ss.str();
}

// ─── swing ───────────────────────────────────────────────────────────────────

static std::string help_swing() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nSWING\n"
     << ANSI_COLOR_WHITE
     << "------------------------------------------------------------------------\n";
  ss << "Swing delays every other 16th note (the 'off-beats') by a fixed tick\n"
     << "offset. A bar = 3840 ticks, a 16th = 240 ticks, an 8th = 480 ticks.\n\n";

  ss << COOL_COLOR_GREEN << "FORMULA\n";
  ss << COOL_COLOR_ORANGE
     << "  offset_ticks = round((swing_pct - 50) / 100.0 * 480)\n\n";

  ss << ANSI_COLOR_WHITE
     << "  50% = perfectly straight (offset 0).  66.7% = full triplet feel.\n"
     << "  DAW presets typically sit in the 54–62% range.\n\n";

  ss << COOL_COLOR_GREEN << "REFERENCE TABLE\n";
  ss << ANSI_COLOR_WHITE
     << "  DAW swing %   Offset (ticks)   Feel\n"
     << "  ----------    --------------   ---------------------------\n"
     << "  50%            0               Perfectly straight\n"
     << "  54%           19               Barely perceptible\n"
     << "  55%           24               Light\n"
     << "  57%           34               Medium\n"
     << "  58%           38               Medium-heavy\n"
     << "  60%           48               Strong\n"
     << "  62%           58               Very strong\n"
     << "  66.7%         80               Full triplet / jazz swing\n\n";

  ss << COOL_COLOR_GREEN << "USAGE PATTERN\n";
  ss << COOL_COLOR_ORANGE
     << "  let pp = 240  // ticks per 16th\n"
     << "  let swng = 24 // e.g. 55% swing\n"
     << "  for (let i = 0; i < 16; i++) {\n"
     << "    let offset = (i % 2 == 0) ? 0 : swng\n"
     << "    if (pattern[i] == 1) note_on_at(gen, ch, i * pp + offset, 10)\n"
     << "  }\n\n";

  ss << ANSI_COLOR_RESET;
  return ss.str();
}

// ─── presets ─────────────────────────────────────────────────────────────────

static std::string help_presets() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\nPRESETS\n"
     << ANSI_COLOR_WHITE
     << "------------------------------------------------------------------------\n";
  ss << "Presets save and restore all parameters for a generator.\n"
     << "Each generator type has its own preset file (FM, sub, drum, etc).\n\n";

  ss << COOL_COLOR_GREEN << "LIST\n";
  ss << ANSI_COLOR_WHITE
     << "  list_presets(gen)              " << COOL_COLOR_ORANGE << "- show all saved presets for this generator type\n";
  ss << ANSI_COLOR_WHITE
     << "  list_presets(drums, \"part\")    " << COOL_COLOR_ORANGE << "- drum part presets: \"bd\",\"sd\",\"hh\",\"oh\",\"cp\",\"fm1\"...\n\n";

  ss << COOL_COLOR_GREEN << "LOAD\n";
  ss << ANSI_COLOR_WHITE
     << "  load_preset(gen, \"name\")       " << COOL_COLOR_ORANGE << "- load a named preset onto gen\n";
  ss << ANSI_COLOR_WHITE
     << "  rand_preset(gen)               " << COOL_COLOR_ORANGE << "- load a random preset\n\n";

  ss << COOL_COLOR_GREEN << "SAVE\n";
  ss << ANSI_COLOR_WHITE
     << "  save_preset(gen, \"name\")       " << COOL_COLOR_ORANGE << "- save current settings as a new preset\n";
  ss << ANSI_COLOR_WHITE
     << "  save_preset(gen, \"name\", true) " << COOL_COLOR_ORANGE << "- overwrite an existing preset (force flag)\n";
  ss << ANSI_COLOR_WHITE
     << "  save_drum_part(dx, \"name\", \"part\") " << COOL_COLOR_ORANGE << "- save one drum voice (\"bd\",\"sd\",\"hh\" etc)\n\n";

  ss << COOL_COLOR_GREEN << "EXAMPLES\n";
  ss << COOL_COLOR_ORANGE
     << "  list_presets(dx)                     // see what FM presets exist\n"
     << "  load_preset(dx, \"kotokoto__\")        // load a preset by name\n"
     << "  save_preset(dx, \"kotokoto__\")        // fails if name already exists\n"
     << "  save_preset(dx, \"kotokoto__\", true)  // overwrite existing preset\n"
     << "  save_preset(dx, \"kotokoto_v2\")       // save as a new name instead\n\n";

  ss << ANSI_COLOR_WHITE
     << "  Without the 'true' flag, saving an existing name prints a warning\n"
     << "  and does nothing — you must pass true to confirm the overwrite.\n\n";

  ss << ANSI_COLOR_RESET;
  return ss.str();
}

// ─── dispatch ────────────────────────────────────────────────────────────────

std::string build_help(const std::string& topic) {
  if (topic.empty())              return help_overview();
  if (topic == "commands"
   || topic == "cmds")            return FormatCommandIndex();
  if (const CommandHelp* cmd = FindCommandHelp(topic))
                                  return FormatCommandHelp(*cmd);
  if (topic == "functions"
   || topic == "func"
   || topic == "builtins")        return help_functions();
  if (topic == "generators"
   || topic == "gen")             return help_generators();
  if (topic == "synths")          return help_generators();
  if (topic == "fmsynth"
   || topic == "fm")              return help_fmsynth();
  if (topic == "subsynth"
   || topic == "sub")             return help_subsynth();
  if (topic == "looper"
   || topic == "loop"
   || topic == "granular")        return help_looper();
  if (topic == "cloud"
   || topic == "graincloud")      return help_cloud();
  if (topic == "xfader"
   || topic == "crossfader")      return help_xfader();
  if (topic == "imagesounder"
   || topic == "imgsounder"
   || topic == "img")             return help_imagesounder();
  if (topic == "drums"
   || topic == "drum"
   || topic == "drumsynth")       return help_drums();
  if (topic == "wavsynth"
   || topic == "wav")             return help_wavsynth();
  if (topic == "fx"
   || topic == "effects"
   || topic == "distort"
   || topic == "reverb"
   || topic == "delay"
   || topic == "resonator")       return help_fx();
  if (topic == "midi")             return help_midi();
  if (topic == "swing"
   || topic == "groove"
   || topic == "timing")           return help_swing();
  if (topic == "presets"
   || topic == "preset"
   || topic == "save"
   || topic == "load")             return help_presets();
  if (topic == "mixer"
   || topic == "mix"
   || topic == "routing")         return help_mixer();
  if (topic == "phasor")         return help_phasor();
  if (topic == "viz"
   || topic == "visual"
   || topic == "visualization"
   || topic == "draw"
   || topic == "display")         return help_viz();

  // Unknown topic — show overview with a note
  std::stringstream ss;
  ss << COOL_COLOR_ORANGE << "\nUnknown help topic: '" << topic << "'\n";
  auto similar = SimilarCommands(topic);
  if (!similar.empty()) {
    ss << "Did you mean:";
    for (const auto& name : similar) ss << " " << name;
    ss << "\n" << ANSI_COLOR_RESET;
    return ss.str();
  }
  ss << ANSI_COLOR_RESET;
  return ss.str() + help_overview();
}

// Notes of all 12 keys for one scale type - handy for working out which
// key a song's chords belong to.
std::string build_keys_ref(int scale_type) {
  static const char* kNames[] = {"C", "C#", "D", "D#", "E", "F",
                                 "F#", "G", "G#", "A", "A#", "B"};
  static const char* kScales[] = {"Major", "Natural Minor", "Harmonic Minor",
                                  "Melodic Minor", "Phrygian"};
  if (scale_type < 0 || scale_type > 4) scale_type = 0;

  auto pad = [](const char* name) {
    std::string s = name;
    return s + std::string(3 - s.size(), ' ');
  };

  std::stringstream ss;
  ss << COOL_COLOR_BLUE << kScales[scale_type] << " Keys\n"
     << COOL_COLOR_MAUVE << "------------------------------------------------------------------------\n";
  for (int root = 0; root < 12; root++) {
    ss << ANSI_COLOR_WHITE << pad(kNames[root]) << COOL_COLOR_MAUVE << "| ";
    auto notes = interpreter_sound_cmds::GetNotesInKey(root, scale_type);
    // last entry is the octave - skip it
    for (size_t i = 0; i + 1 < notes.size(); i++) {
      ss << COOL_COLOR_PINK2 << pad(kNames[notes[i] % 12]);
    }
    ss << "\n";
  }
  if (scale_type == 0) {
    ss << COOL_COLOR_MAUVE << "Relative minor = 6th note of the major key (C major = A minor)\n";
  }
  ss << COOL_COLOR_MAUVE << "print_keys(scale): ";
  for (int i = 0; i < 5; i++) {
    ss << (i == scale_type ? ANSI_COLOR_WHITE : COOL_COLOR_MAUVE) << kScales[i]
       << "(" << i << ")  ";
  }
  ss << "\n" << ANSI_COLOR_RESET;
  return ss.str();
}

std::string build_midi_ref() {
  // clang-format off
  std::stringstream ss;

  auto note = [&](const char* name, int num) {
    ss << ANSI_COLOR_WHITE << name << ":" << COOL_COLOR_PINK2 << num << " ";
  };

  ss << COOL_COLOR_BLUE << "Midi Note Reference\n"
     << COOL_COLOR_MAUVE << "------------------------------------------------------------------------\n";

  auto row = [&](const char* label, int base) {
    ss << COOL_COLOR_MAUVE << label << " ";
    note("C",  base);      note("C#", base+1);
    note("D",  base+2);    note("D#", base+3);
    note("E",  base+4);    note("F",  base+5);
    note("F#", base+6);    note("G",  base+7);
    note("G#", base+8);    note("A",  base+9);
    note("A#", base+10);   note("B",  base+11);
    ss << "\n";
  };

  row(" -", 0);
  row(" 0", 12);
  row(" 1", 24);
  row(" 2", 36);
  row(" 3", 48);
  row(" 4", 60);
  row(" 5", 72);

  ss << "\n";
  ss << COOL_COLOR_BLUE << "Chord Progressions\n"
     << COOL_COLOR_MAUVE << "------------------------------------------------------------------------\n"
     << COOL_COLOR_PINK2
     << "  I-IV-V   I-V-vi-IV   I-vi-IV-V   vi-ii-V-I   vi-IV-I-V\n\n";

  ss << COOL_COLOR_BLUE << "Chord Mods\n"
     << COOL_COLOR_MAUVE << "------------------------------------------------------------------------\n"
     << ANSI_COLOR_WHITE << "  None" << COOL_COLOR_PINK2 << "(0)  "
     << ANSI_COLOR_WHITE << "Seventh" << COOL_COLOR_PINK2 << "(1)  "
     << ANSI_COLOR_WHITE << "Seventh Inv" << COOL_COLOR_PINK2 << "(2)  "
     << ANSI_COLOR_WHITE << "Root Inv" << COOL_COLOR_PINK2 << "(3)  "
     << ANSI_COLOR_WHITE << "Power" << COOL_COLOR_PINK2 << "(4)\n\n";

  ss << COOL_COLOR_BLUE << "Key Mods\n"
     << COOL_COLOR_MAUVE << "------------------------------------------------------------------------\n"
     << ANSI_COLOR_WHITE << "  None" << COOL_COLOR_PINK2 << "(0)  "
     << ANSI_COLOR_WHITE << "Natural Minor" << COOL_COLOR_PINK2 << "(1)  "
     << ANSI_COLOR_WHITE << "Harmonic Minor" << COOL_COLOR_PINK2 << "(2)  "
     << ANSI_COLOR_WHITE << "Melodic Minor" << COOL_COLOR_PINK2 << "(3)  "
     << ANSI_COLOR_WHITE << "Phrygian" << COOL_COLOR_PINK2 << "(4)\n\n";

  ss << COOL_COLOR_BLUE << "Filters\n"
     << COOL_COLOR_MAUVE << "------------------------------------------------------------------------\n"
     << COOL_COLOR_PINK2
     << "  LPF1  HPF1  LPF2  HPF2  BPF2  BSF2  LPF4  HPF4  BPF4\n\n";

  ss << COOL_COLOR_BLUE << "Scales\n"
     << COOL_COLOR_MAUVE << "------------------------------------------------------------------------\n"
     << ANSI_COLOR_WHITE << "  Major: " << COOL_COLOR_PINK2 << "W W H W W W H"
     << ANSI_COLOR_WHITE << "   Minor: " << COOL_COLOR_PINK2 << "W H W W H W W"
     << "\n";

  ss << ANSI_COLOR_RESET;
  // clang-format on
  return ss.str();
}

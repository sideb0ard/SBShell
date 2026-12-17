# SBShell User Guide

> **[⬇ Source Code on Codeberg](https://codeberg.org/sideb0ard/SBShell)**

<iframe width="100%" height="315"
  src="https://www.youtube.com/embed/CE3KD_9QHqI"
  frameborder="0" allowfullscreen style="border:1px solid #1e1e1e; border-radius:4px; margin:16px 0;">
</iframe>

Soundb0ard Shell is my Unix shell inspired music making environment. Rather than being the shell around an operating system, it is a shell around an audio mixing desk with several music instruments - FM synth, subtractive synth, drum synth, granular looper, one-shot sample player, and image sounder (spectrogram synthesis from PNG images). You control the shell via a javascript-like programming language called Slang.

Once launched from the command line, you enter an interactive shell where you can type commands. The color scheme is designed for a dark terminal.

Once you have successfully followed the [BUILD](BUILD.md) instructions, you launch it from the projet root with:
```bash
build/Sbsh
```

---

## 0. Where am i?

After running `build/Sbsh` you should find yourself at an `SB#>` prompt where you can start typing. You're goto command is `ps`. In Unix this would be 'process status', for SBShell, it's more like 'program status' - it shows you mixer stats like volume and BPM; it shows you environment variables, which can be standard objects like numbers, strings and booleans, and also its special sauce --  sound generator objects like FMSynth, MiniSynth, DrumSynth, or Sampler; and it shows the running Processes. More about all of that below..

## 1. Code syntax

Slang is based upon [Monkey](https://monkeylang.org/) and all monkey code should be valid. e.g.

```
// Integers & arithmetic expressions...
let version = 1 + (50 / 2) - (8 * 3);

// ... and strings
let name = "The SBShell Programming Language - Slang!";

// ... booleans
let audioProgrammingFun = true;

// ... arrays & hash maps
let pals = [{"name": "Kenny", "age": 53}, {"name": "Pat", "age": 51}];

// User-defined functions...
let getName = fn(person) { person["name"]; };
getName(pals[0]); // => "Kenny"
getName(pals[1]); // => "Pat"

print(len(pals)); // prints: 2

let fibonacci = fn(x) {
  if (x == 0) {
    0
  } else {
    if (x == 1) {
      return 1;
    } else {
      fibonacci(x - 1) + fibonacci(x - 2);
    }
  }
};

fibonnaci(14); // => 377

// `newAdder` returns a closure that makes use of the free variables `a` and `b`:
let newAdder = fn(a, b) {
    fn(c) { a + b + c };
};
// This constructs a new `adder` function:
let adder = newAdder(1, 2);

adder(8); // => 11
```

## 2. Audio! Sound Generators

Ok! How do i make noise?!

```javascript
// whats going on?
ps
```

 ![SoundB0ard ps command](images/sbshell_ps_full.png "ps command output")

```javascript
// you'll see various synths already created in the environment.
// such as 'dx', 'dx2', 'dx3' - these are instances of the DX Synth,
// 'mo' the MiniSynth, and 'sbdrum', 'sb2', both drum machine instances,
// plus several one-shot sample players with names like 'bd', bdd', 'cp', 'sn'
// This is my default setup but you can create as many of these sound
// generators as you like.
```

Lets try a DX synth first.

All sound generators can be triggered via the `note_on(..)` function, which takes a sound generator for the first param and a MIDI note for the second param.

```javascript
note_on(dx, 44);

// try a chord
note_on(dx, [44, 48, 51]);
```

\ Um, ok, i have no idea what those numbers are? 
/ Soundb0ard deals directly with MIDI numbers. There is a built-in guide you can print with `midi_ref()`

```javascript
SB#> midi_ref()
SB#> Midi Note Reference
------------------------------------------------------------------------
 - C:0 C#:1 D:2 D#:3 E:4 F:5 F#:6 G:7 G#:8 A:9 A#:10 B:11
 0 C:12 C#:13 D:14 D#:15 E:16 F:17 F#:18 G:19 G#:20 A:21 A#:22 B:23
 1 C:24 C#:25 D:26 D#:27 E:28 F:29 F#:30 G:31 G#:32 A:33 A#:34 B:35
 2 C:36 C#:37 D:38 D#:39 E:40 F:41 F#:42 G:43 G#:44 A:45 A#:46 B:47
 3 C:48 C#:49 D:50 D#:51 E:52 F:53 F#:54 G:55 G#:56 A:57 A#:58 B:59
 4 C:60 C#:61 D:62 D#:63 E:64 F:65 F#:66 G:67 G#:68 A:69 A#:70 B:71
 5 C:72 C#:73 D:74 D#:75 E:76 F:77 F#:78 G:79 G#:80 A:81 A#:82 B:83
```

and lots of built in functions for using midi numbers:
```javascript
SB#> notes_in_key(44)
SB#> [44, 46, 48, 49,  51, 53, 55, 56]
print_notes(notes_in_key(44))
SB#> Notes:[44, 46, 48, 49,  51, 53, 55, 56]
G# A# C C# D# F G G#
print_notes(notes_in_key(44, 1))
SB#> Notes:[44, 46, 47, 49,  51, 52, 54, 56]
G# A# B C# D# E F# G#
notes_in_chord(44, 44)
SB#> [44, 48, 51]
SB#> note_on(dx, notes_in_chord(44, 44))
```

To work out which key a song is in, print the notes of all 12 keys and find
the row that contains every chord's notes. `print_keys(scale=0)` uses the same
scale numbers as `notes_in_key` (0=major, 1=natural minor, ...):
```javascript
SB#> print_keys()
Major Keys
------------------------------------------------------------------------
C  | C  D  E  F  G  A  B
C# | C# D# F  F# G# A# C
D  | D  E  F# G  A  B  C#
...
Relative minor = 6th note of the major key (C major = A minor)
SB#> print_keys(1)   // all natural minor keys
```

`notes_in_chord(root, key, mod, scale)` builds a chord from scale degrees in a key —
chord quality (major/minor/dim) comes automatically from where the root sits in the scale.
```javascript
# mod:   0=triad  1=seventh  2=seventh_inv  3=root_inv  4=power  5=ninth
# scale: 0=major  1=nat_minor  2=harm_minor  3=mel_minor  4=phrygian

notes_in_chord(48, 36, 0)      # C3 triad in key of C major → major triad
notes_in_chord(48, 36, 1)      # C3 seventh in key of C major → Cmaj7
notes_in_chord(48, 36, 5)      # C3 ninth in key of C major → Cmaj9
notes_in_chord(48, 45, 5, 1)   # C3 ninth in key of A natural minor → Cm9
```

`chord_notes(root, type, mod)` builds a chord from intervals only — no key needed. Useful when you know the chord but not the key:
```javascript
# type: 0=major  1=minor  2=diminished  3=power  4=sus2  5=sus4
# mod:  0=triad  1=min7   2=maj7        3=inv_min7        4=inv_maj7

chord_notes(51)           # D# major triad
SB#> [51, 55, 58]
chord_notes(51, 1)        # D# minor triad
SB#> [51, 54, 58]
chord_notes(51, 1, 1)     # D# minor 7
SB#> [51, 54, 58, 61]
chord_notes(56, 1, 1)     # G# minor 7
SB#> [56, 59, 63, 66]

# Play a D# min7 > G# min7 progression:
note_on(dx, chord_notes(51, 1, 1), dur=1000)
note_on_at(dx, chord_notes(56, 1, 1), 1000, dur=1000)
```

Try some other DX synth:

```javascript
SB#> note_on(dx2, 24, dur=700) // C
SB#> note_on(dx2, 26, dur=1700)

SB#> note_on(dx3, 69, dur=200)
SB#> note_on(dx3, 74, dur=2700)
```

### FM Synth - fmsynth()

View the DX parameters via:
```javascript
SB#> info dx
## FM SZYNTHZZZZZZZizzzzer (LOUIS) ####
## Voice Section ####################################
   algo:0 vol:0.80 pan:0.00 pitchbend:0
   midi_osc:1 porta:0.00 pitchrange:12 op4fb:4.29
   vel2att:0 note2dec:0 reset2zero:0 legato:0
   op1out:95.00 op2out:70.00 op3out:50.00 op4out:0.00

## Operator 1 ####################################
   o1wav: SINE(0)  o1rat:1.00 o1det:0.00 o1sus:0
   e1att:5.00 e1dec:4.00 e1sus:0.30 e1rel:200.00
   op1freq:103.83

## Operator 2 ####################################
   o2wav: SINE(0)  o2rat:3.00 o2det:0.00 o2sus:0
   e2att:11.00 e2dec:400.00 e2sus:1.00 e2rel:1003.33
   op2freq:103.83

## Operator 3 ####################################
   o3wav: SINE(0)  o3rat:4.00 o3det:0.00 o3sus:0
   e3att:100.00 e3dec:4.00 e3sus:0.20 e3rel:1003.33
   op3freq:103.83

## Operator 4 ####################################
   o4wav: SINE(0)  o4rat:3.00 o4det:2.60 o4sus:0
   e4att:5.00 e4dec:1743.61 e4sus:0.00 e4rel:803.67
   op4freq:103.83

## LFO Routing ####################################
   l1_wav:sine(0) l1_int:0.20 l1_rate:0.38
   l1_dest1:dx_dest_none
   l1_dest2:dx_dest_none
   l1_dest3:dx_dest_none
   l1_dest4:dx_dest_none

SB#>
```

All the paramaters can be changed via the following syntax:
`set <sound_generator_name>:<param_name> val`;
e.g. `set dx:o2rat 4.7`

`ratioz()` returns the operator ratio table (the same 64 values the synth picks from
when randomizing) as an array, so you can index into it:
```javascript
let r = ratioz();
set dx:o2rat r[8];               // 2.0
set dx:o3rat rand(r);           // random ratio from the table
```

How the operators are connected is controlled via the `algo`. You can view an ASCII diagram of them via the command `algoz()`:

```javascript
SB#> algoz()
SB#> DX Algos:
  0.    1.    2.      3.    4.     5.        6.        7.

  4
  |
  3     3 4   3       4
  |     \ |   |       |
  2       2   2 4   2 3   2  4      4            4
  |       |   |/    |/    |  |    / | \          |
  1       1   1     1     1__3   1__2__3   1__2__3   1__2__3__4
```

The bottom row are the operators sent to the DCA. E.g. in `algo` 0, Op1 is being sent to the output, Op2 is modulating op1, op3 is modulating op2, op3 is mod'ing op4; whereas `algo` 7 all the operators are being sent to the output, i.e pure addictive synth.



```javascript
// Trigger a kick drum on a drum synth    (note 0)
note_on(sbdrum, 0);

// clap (note 2)
note_on(sbdrum, 2);

// what else?
info sbdrum;

// bd(0) // sd(1) // cp(2) // hh(3) // oh(4) ..

// play a long bass note on an FM Synth (midi 20 - G#)
note_on(dx, 20, dur = 5000);
```


```javascript
// Load a preset
load_preset(sbdrum, "TR808");
note_on(sbdrum, 0);

// Try different velocities (0-127)
note_on(sbdrum, 1, vel = 127);  // Loud snare
note_on(sbdrum, 1, vel = 40);   // Quiet ghost note

```

---

## 2. Sound Generators

SoundB0ard has five types of sound generators:

### Drum Machine - drumsynth()
Synthesized drums with 9 voices: kick, snare, closed hat, clap, open hat, 3 FM toms, and a laser zap.

```javascript
let drums = drumsynth();
load_preset(drums, "TR808");   // Classic 808
load_preset(drums, "TR909");   // Punchy 909
load_preset(drums, "DILLA");   // Warm, lo-fi

list_presets(drums);          // list full kit presets
list_presets(drums, "sd");    // list presets for one voice (bd/sd/hh/oh/cp/fm1/fm2/fm3/lz)
save_preset(drums, "NEWPRESETNAME"); // to save a new preset

// Save/load individual drum voices across presets:
// part names: bd / sd / hh / oh / cp / fm1 / fm2 / fm3 / lz
save_drum_part(drums, "MY_KIT", "bd");       // save just the kick from current settings
load_drum_part(drums, "TR808", "bd");        // load 808 kick into current kit
load_drum_part(drums, "TR909", "sd");        // swap in a 909 snare

// Random sounds:
rand(drums);           // new random kit
rand(drums, "sd");     // re-roll just the snare (any part name above)

// rand() keeps each voice's vol, pan and delay settings, so your mix balance
// survives. Values stay in ranges that suit each drum: kick 38-65 Hz, snare
// body 140-260 Hz, closed hats short and open hats long, clap voices spread
// out in time, and FM voices come out as a tom, a metallic hit or a blip,
// with the modulator envelope never slower than the carrier's. Kick extras
// (chirp, click noise, FM, distortion) only switch on some of the time.
// Like a good roll? save_drum_part(drums, "NAME", "sd") before rolling again.

// Drum voices (MIDI note numbers):
// 0 = Kick
// 1 = Snare
// 2 = Clap
// 3 = Closed Hi-Hat
// 4 = Open Hi-Hat
// 5-7 = FM Toms
// 8 = Laser
```

### FM Synth - fmsynth()
4-operator FM synthesis for bells, bass, keys, and experimental sounds.

```javascript
let dx1 = fmsynth();
load_preset(dx1, "BASS");
note_on(dx1, 36);  // C1 - deep bass note
note_on(dx1, 60);  // C3 - middle C
note_on(dx1, notes_in_chord(40, 36)); // play a E(40) chord in the key of C(36)

midi_ref(); // midi note reference and other info
Midi Notes:
- C:0  C#:1  D:2  D#:3  E:4  F:5  F#:6  G:7  G#:8  A:9  A#:10 B:11
0 C:12 C#:13 D:14 D#:15 E:16 F:17 F#:18 G:19 G#:20 A:21 A#:22 B:23
1 C:24 C#:25 D:26 D#:27 E:28 F:29 F#:30 G:31 G#:32 A:33 A#:34 B:35
2 C:36 C#:37 D:38 D#:39 E:40 F:41 F#:42 G:43 G#:44 A:45 A#:46 B:47
3 C:48 C#:49 D:50 D#:51 E:52 F:53 F#:54 G:55 G#:56 A:57 A#:58 B:59
4 C:60 C#:61 D:62 D#:63 E:64 F:65 F#:66 G:67 G#:68 A:69 A#:70 B:71
5 C:72 C#:73 D:74 D#:75 E:76 F:77 F#:78 G:79 G#:80 A:81 A#:82 B:83
Chord Progressions: I-IV-V, I-V-vi-IV, I-vi-IV-V, vi-ii-V-I vi-IV-I-V
Chord Mods: None(0), Seventh(1), Seventh Inv(2) Root Inv(3) Power(4)
Key Mods: None(0), Natural Minor(1), Harmonic Minor Inv(2) Melodic Minor(3) Phrygian(4)
Filters: LPF1, HPF1, LPF2, HPF2, BPF2, BSF2, LPF4, HPF4, BPF4
Major Scale: W W H W W W H // Minor Scale: W H W W H W W

SB#> notes_in_key(36)
SB#> [36, 38, 40, 41,  43, 45, 47, 48]
print_notes(notes_in_key(36))
SB#> Notes:[36, 38, 40, 41,  43, 45, 47, 48]
C D E F G A B

```

#### Random patches - rand(dx)

`rand(dx)` makes a new random patch. Rather than rolling every setting independently (which mostly gave muddy or silent patches), it follows some basic FM sound-design rules:

- **It picks a type first**: pluck, keys, pad, bass or bell. The type sets the envelope shapes and how much modulation there is. `info(dx)` shows it in the patch name, e.g. `-- random pad UNSAVED--`.
- **Carriers** (the operators you hear in the chosen algorithm) set pitch and loudness. op1 is a carrier in every algorithm and always plays the note itself (ratio 1.0), so random patches are in tune and have a solid fundamental. Other carriers sit on octaves and simple harmonics (0.5, 1, 2, 3, 4), slightly detuned in opposite directions for width, and all carriers are loud (output 82-99).
- **Modulators** shape the tone, and are never slower than op1: their attack, decay and release are each no longer than op1's, and their sustain is no higher. So the brightness arrives with the note and has faded by the time the note does. Their output levels stay in 55-92, so each one is actually audible, with less depth for high ratios, which get harsh quickly. Ratios are mostly whole numbers for harmonic tones; bells (and now and then other types) get inharmonic ratios like 1.41 or 3.46 for a metallic sound.
- **No noise waveforms**, mostly sines, with some triangle, saw and square.
- **Voice**: portamento is usually off (short 15-150 ms glides when it's on, more often on basses), op4 feedback is mostly light, and the LFO is either off, a slow wobble of the modulators' levels (a moving timbre), tremolo on the carriers, or gentle vibrato on all four operators (never on basses).

LFO destinations (`l1_dest1`-`l1_dest4`, one per operator) take 0 = off, 1 = amp (tremolo on a carrier, a timbre wobble on a modulator) or 2 = vibrato. Vibrato depth is `l1_int` × 2 semitones. Put it on every operator to bend the whole note; on just one operator it pulls that operator out of tune with the rest, which on a modulator gives a shimmering, chorus-like timbre.

If you like a result, save it straight away with `save_preset(dx, "NAME")`: the next `rand(dx)` replaces it.

### Subtractive Synth - subsynth()
Classic analog-style synthesis with oscillators and filters.

```javascript
let synth = subsynth();
load_preset(synth, "PAD");
note_on(synth, notes_in_chord(24, 24), vel = 100, dur = 2000);
```

### Granular Looper - loop()
Granular synthesis engine for looping, slicing and mangling audio samples.

```javascript
let clavl = loop(perc/808clave.aif);
set clavl:len 8;
```

#### Looper Parameters

```javascript
set clavl:speed 2;        // Playback speed multiplier
set clavl:pitch 1.5;      // Pitch ratio (independent of speed)
set clavl:mode 0;         // 0=LOOP, 1=STATIC, 2=SMUDGE
set clavl:len 4;          // Loop length in bars
set clavl:poffset 4;      // Pattern offset (0-15, in sixteenths)
set clavl:plooplen 8;     // Pattern loop length (1-16 sixteenths)
```

#### Looper FX

The Granular Looper has built-in rhythmic FX that remap, gate or pitch-shift the 16 sixteenth-note slices within a bar. Each FX is triggered with `set` and lasts for one bar, then playback returns to normal. Fire them from a computation for repeating use.

**Slice Remap FX** — these rearrange which sixteenth-note slice plays at each step:

```javascript
set clavl:scramble 1;     // Randomise slice order (anchors beat 1 of each group of 4)
set clavl:stutter 1;      // Repeat slices with random holds — stuttery/glitchy
set clavl:reverse 1;      // Play the whole buffer backwards for one bar
set clavl:speedulate 1;   // Half-speed, double-speed, or mixed — randomly chosen
set clavl:slowdown 1;     // Tape-stop deceleration — normal start, stutters to a halt
set clavl:repeat 1;       // Beat repeat — locks onto a slice and repeats it (2x, 4x, 8x)
set clavl:strobe 1;       // Alternates between an anchor slice and normal playback
```

**Gate FX** — silences specific steps for a rhythmic chop (can stack with slice FX):

```javascript
set clavl:gate 1;         // Rhythmic gate — randomly picks off-beat, sparse, syncopated, or random pattern
```

**Pitch FX** — per-step pitch shifting (can stack with slice FX and gate):

```javascript
set clavl:pitch_ramp 1;      // Smooth pitch ramp across the bar (up, down, or V-shape)
set clavl:octave_jump 1;     // Random octave shifts per step (0.5x, 1x, 2x)
set clavl:pitch_staircase 1; // Chromatic staircase — steps up or down by semitones
```

#### Granular Engine Controls

The looper uses an N-grain pool (up to 16 simultaneous grains). New grains are launched at regular intervals; grain overlap controls how many play simultaneously.

```javascript
set clavl:grain_overlap 0.2; // Overlap between grains: 0.0-0.9 (default 0.2)
set clavl:grain_env 0;       // Envelope shape: 0=Tukey (default), 1=Hann
set clavl:grains_per_sec 15; // Grain launch rate
set clavl:grain_dur_ms 80;   // Grain duration in milliseconds
set clavl:grain_spray_ms 10; // Random position offset per grain (ms)
set clavl:quasi_grain_fudge 0; // Random duration variation
```

**`grain_overlap`** — fraction of each grain's duration that overlaps with the next:
- `0.0` — no overlap, grains are back-to-back (possible small gaps)
- `0.2` — default, 20% overlap; clean loops, sound identical to previous behaviour
- `0.5` — 50% overlap; 2 grains always active, slightly smeared onset transients
- `0.7–0.9` — 3–10 grains active; dense granular cloud, drums lose punch, pads become washy

**`grain_env`** — amplitude envelope applied to each grain:
- `0` = **Tukey** (default): flat top with cosine-tapered edges. Safe for loops — grains sum to constant volume at any overlap. Switch to Hann for classic granular texture.
- `1` = **Hann**: full bell curve, zero at both ends. Best at 50% overlap; creates the characteristic granular "shimmer". Good for pads/atmospherics, not drums.

**Effect of increasing overlap:**
```javascript
// Loop/drum safe — sounds the same as before
set clavl:grain_overlap 0.2;

// Start to hear smearing — good for atmospheric pads
set clavl:grains_per_sec 8;
set clavl:grain_overlap 0.5;
set clavl:grain_env 1;        // switch to Hann for texture

// Dense granular cloud
set clavl:grains_per_sec 20;
set clavl:grain_dur_ms 150;
set clavl:grain_overlap 0.8;
set clavl:grain_env 1;
set clavl:grain_spray_ms 30;  // spray adds pitch shimmer
```

**Example: triggering FX from a computation**

```javascript
let fx_comp = comp()
{
  setup()
  {
    let lp = loop(perc/808clave.aif);
    set lp:len 4;
  }
  run()
  {
    // Scramble every 4th bar
    if (count % 4 == 3) {
      set lp:scramble 1;
    }
    // Gate + pitch ramp on bar 8
    if (count % 8 == 7) {
      set lp:gate 1;
      set lp:pitch_ramp 1;
    }
  }
}
```

#### Multi-buffer

Load multiple audio files into a single looper. Each becomes a `buf[N]` with its own per-buffer settings. One buffer is designated the **primary** — it drives loop timing, rhythmic FX, and pitch patterns. By default this is `buf[0]`, but you can change it at any time.

```javascript
let lp = loop(dloops/techNOBe.wav);   // buf[0] — primary by default
add_buf(lp, "dloops/steveMUR.wav");   // buf[1]
add_buf(lp, "dloops/jazzloop.wav");   // buf[2]
```

Use `primary N` to designate a different buffer as primary:

```javascript
set lp:primary 1;   // buf[1] is now the primary
set lp:primary 0;   // back to buf[0]
```

**Per-buffer parameters** — use `buf[N]:param` syntax to target a specific buffer:

```javascript
set lp:buf[1]:pitch 1.5;      // pitch ratio for buf[1]
set lp:buf[1]:speed 0.5;      // playback speed multiplier
set lp:buf[1]:gain 0.8;       // amplitude (0.0+, default 1.0)
set lp:buf[1]:distortion 0.3; // soft-clip distortion (0.0-1.0)
set lp:buf[1]:len 2;          // loop length in bars
set lp:buf[1]:poffset 4;      // pattern offset (0-15 sixteenths)
set lp:buf[1]:plooplen 8;     // pattern loop length (1-16 sixteenths)
set lp:buf[1]:pinc 2;         // pattern step increment
```

Note: granular engine params (`grains_per_sec`, `grain_dur_ms`, `grain_overlap`, etc.) are **global** — they apply to all buffers in the looper.

#### shhh mode

On each grain launch, shhh compares the RMS loudness of all loaded buffers over a short window and picks one source based on the mode. Inspired by Nnirror's https://nnirror.gumroad.com/l/shhh - which i found about through Nathan Ho's SuperCollider port!

```javascript
set lp:shhh 1;                  // 1=quietest source, 2=loudest source, 0=off
set lp:shhh_window_ms 80;       // RMS window in ms (0 = use grain duration)
set lp:shhh 0;                  // disable, back to normal
```

**shhh modes:**
- `0` — off (default): normal playback from primary buffer
- `1` — **quietest**: always pick the quieter source
- `2` — **loudest**: always pick the louder source

shhh and the buffer xfader are mutually exclusive — shhh takes priority when enabled.

#### Buffer xfader

Assign buffers to the left and right sides of an internal crossfader. The xfader uses a constant-power (cos/sin) law for smooth transitions. Operates independently from shhh mode.

```javascript
set lp:xfl 0;         // assign buf[0] to the Left side
set lp:xfr 1;         // assign buf[1] to the Right side
set lp:xfpos -1;      // full left (buf[0] only)
set lp:xfpos 0;       // centre (equal mix)
set lp:xfpos 1;       // full right (buf[1] only)
set lp:xfspeed 0.002; // ramp rate in position units per sample (default 0.002)
set lp:xfclear 1;     // clear all assignments, reset position to centre
```

Multiple buffers can be assigned to each side — all get the same crossfade gain:

```javascript
set lp:xfl 0;   // buf[0] on left
set lp:xfl 2;   // buf[2] also on left
set lp:xfr 1;   // buf[1] on right

// Automate a slow crossfade over a bar
sched(0, -1, 1, pp*16, "set lp:xfpos %");
```

#### Granulate FX — live granular processing

Route any sound generator through the same grain engine as `loop()` using `add_fx`:

```javascript
let dx = fmsynth();
add_fx(dx, "granulate");    // or "gran" for short

// Dry/wet and all grain controls available as fx params:
set dx:fx0:wet 0.7
set dx:fx0:grain_overlap 0.5
set dx:fx0:grain_env 1          // Hann for shimmer
set dx:fx0:grains_per_sec 12
set dx:fx0:grain_dur_ms 120
set dx:fx0:grain_spray_ms 20    // position randomisation = pitch shimmer
```

The FX captures incoming audio into a 10-second ring buffer. Grains read from slightly behind the write head, so the input is always captured before it's granulated. The same `grain_overlap` / `grain_env` / `grain_dur_ms` / `grain_spray_ms` params work identically to `loop()`.

**Typical uses:**
- `grain_env 1` + high `grain_spray_ms` on a pad → smeared, shimmering texture
- Low `grains_per_sec` + `grain_env 0` (Tukey) on a drum bus → subtle thickening without smear
- Automate `wet` in a computation to fade in/out the granular texture mid-performance

### Grain Cloud - cloud()
A playable granular instrument, as opposed to the looper's bar-locked loop playback (inspired by Delta-V SpaceCraft). A playhead sits somewhere in the sample, and grains fire from it either at a free rate or on the tempo grid. Each new grain takes the **next pitch from the held notes**, so how notes sound depends on the grain settings:

- dense, overlapping grains: the held notes blend into a **chord / pad**
- sparse, short grains: they step one at a time as an **arpeggio** (best with `sync`)
- long grains: overlapping sample slices **layered** at each note's pitch

It is silent until it gets notes (or `drone 1`).

```javascript
let c = cloud(drones/deepdrone.aiff);
set c:pos 30;                          // playhead at 30% of the sample
note_on(c, [60, 63, 67], dur = 4000);  // grains cycle C, Eb, G
```

#### Playhead and grains

```javascript
set c:pos 30;           // playhead position, 0-100% of the sample
set c:scan 0.1;         // playhead drift: 1 = real-time, 0 = frozen (default), negative = backwards
set c:spray 20;         // random start offset per grain, ms
set c:rate 20;          // grains per second (free mode)
set c:sync 16;          // grains per bar on the tempo grid (16 = 16ths, 12 = 8th triplets); 0 = free
set c:grain_ms 100;     // grain length in ms, independent of rate
set c:grain_env 1;      // 0 = Tukey, 1 = Hann (default)
set c:grain_attack 0.5; // where the grain envelope peaks: 0.05 = percussive, 0.5 = symmetric
set c:grain_ramp 0.2;   // Tukey ramp fraction (0-0.5)
set c:gain 1;           // sample gain (distortion 0-1 soft-clips each grain)
```

The cloud has 128 grain slots. If `rate` × `grain_ms` asks for more overlapping grains than that, launches are skipped, and `info c` shows how many.

#### Notes and pitch

```javascript
set c:root 45;          // MIDI note that plays the sample at its own pitch (sets every sample)
set c:root -1;          // back to the root guessed when the sample loaded
set c:pitch 1;          // global pitch ratio, -4..4; below 0 grains play backwards
set c:arp 0;            // note order: 0 = as played, 1 = up, 2 = down, 3 = random
set c:hold 1;           // latch notes after note off; hold 0 releases them
set c:clear 1;          // release all notes
set c:drone 1;          // with no notes held, play each sample at its own pitch
set c:attack 10;        // per-note attack, ms
set c:release 300;      // per-note release, ms
```

When a sample loads, the cloud guesses its pitch and uses that as the sample's root, so the notes you play come out in tune. `info c` shows each sample's root and how it was found, e.g. `root:A1+29c(detected 82%)`. The guess keeps the cents, so a sample recorded slightly sharp or flat is pulled into tune. Samples without a clear pitch, such as noise, drums or dense textures, keep the C4 default and show `(no pitch found)`.

The guess comes in two kinds. For single notes, basses and leads it finds the repeating period, using FFT autocorrelation. For chords and pads, which have no single period, it reports the root of the major or minor chord that best matches the spectrum, labelled `chord`. Chord guesses never score above 60%.

Treat the guess as a starting point:
- The note is usually right.
- The octave is less reliable: a drone can come out an octave or two too high or low.
- Low scores (under about 40%) are worth checking by ear.

Set `root` yourself to override the guess, and use `set c:root -1` to go back to it.

Velocity sets each grain's volume. A grain's volume is fixed when it starts, so note envelopes shape the cloud grain by grain: with very long grains, a release won't cut off grains that are already playing.

#### Two samples

Like SpaceCraft's two engines, a cloud can hold a second sample. Both share the notes, grain settings and LFO. Each has its own playhead and tuning.

```javascript
add_buf(c, "drones/airPal.aiff");  // second sample (a cloud holds 2: a third add_buf is an error)
set c:xfade 0.5;        // blend: 0 = buf[0] only, 1 = buf[1] only (default 0.5)
set c:xmode 0;          // 0 = mix: each firing launches a grain from both samples (constant-power)
                        // 1 = scatter: each grain picks one sample, weighted by xfade
set c:buf[1]:pos 60;    // per-sample playhead
set c:buf[1]:scan 0.2;  // per-sample drift
set c:buf[1]:tune -12;  // per-sample tuning in semitones (2.5 = 2 semitones + 50 cents)
set c:buf[1]:root 50;   // per-sample root (guessed on load, like buf[0])
set c:buf[1]:gain 0.8;  // per-sample gain (distortion works the same)
set c:pos 30;           // without buf[N], pos/scan/tune/root/gain/distortion set both samples
```

A second sample added with `add_buf` starts at the first sample's `pos` and `scan`. Each sample has its own `root`, guessed when it loads. A played note shifts each sample by its distance from that sample's root, so two samples recorded in different keys both play the note you hold. Use `tune` for deliberate intervals, such as a sample an octave or a fifth away from the other. Mix mode launches two grains per firing, so it uses grain slots twice as fast (the pool has 128).

#### Position LFO

A tempo-synced LFO that moves where grains start, relative to the playhead:

```javascript
set c:lfo_depth 10;     // max offset either side of the playhead, % of sample (0 = off)
set c:lfo_rate 0.25;    // cycles per bar (0.25 = one sweep every 4 bars)
set c:lfo_shape 0;      // 0 = sine, 1 = triangle, 2 = saw
```

#### Recipes

```javascript
// Smooth pad: held notes become a chord
set c:rate 80; set c:grain_ms 200; set c:lfo_depth 3; set c:lfo_rate 0.25;

// Tempo-synced arp: notes step on 16ths
set c:sync 16; set c:grain_ms 60; set c:grain_attack 0.05;
set c:hold 1; note_on(c, [48, 55, 60, 63, 67]);

// Polyrhythm: two clouds, 5 notes on 16ths against 3 on 8th triplets
set c2:sync 12; set c2:hold 1; note_on(c2, [72, 75, 79]);

// Layering: long overlapping slices
set c:rate 2; set c:grain_ms 2000;

// Reversed shimmer
set c:pitch -1; set c:spray 40; set c:scan 0.05;
```

### Sample Player

Load and play audio samples from the `wavs/` directory:

Add your own samples and directories here.

#### List samples

```javascript
// list all directories within `wavs/`
ls

// list contents of specific directory
ls bd
```


#### Loading Samples

```javascript
// preview a sound
play bd/mawkick.aiff;

// Load a sample using the relative path
let kick = sample(bd/kick8.aif);
let snare = sample(sd/2snare.aif);
let sh = sample(perc/chezShaker.aiff);

// Samples are organized in directories:
// bd/   - bass drums
// sd/   - snares
// cp/   - claps
// ch/   - closed hats
// oh/   - open hats
// perc/ - percussion
```

#### Playing Samples

```javascript
// Trigger a sample
note_on(kick, 1);  // Note number ignored for samples

// Control playback
vol kick 0.8;
pan kick 0.2;   // Pan right (range -1.0 to 1.0)

// Pitch shifting
set kick:pitch 1.5;   // 1.5x speed (higher pitch)
set kick:pitch 0.5;   // 0.5x speed (lower pitch)
```

---
### Image Sounder - imagesounder()

Treats a PNG image as a spectrogram: columns play left-to-right, rows map to frequency bins (log scale), and pixel brightness controls amplitude. Inspired by Photo Sounder / Nnirror's Facet.

```javascript
let img = imagesounder("/tmp/sierpinski.png");
vol img 0.8;
```

#### Parameters

```javascript
set img:speed 512    // samples per column — lower = faster playback (default 512)
set img:lo    80     // low frequency Hz (default 80)
set img:hi    8000   // high frequency Hz (default 8000)
set img:gain  0.3    // output level multiplier (default 0.3)
```

Each column is RMS-normalised so sparse and dense columns play at consistent loudness. Frequency mapping is logarithmic (equal octave spacing per row). The image loops continuously; current position shows as `col:N/W` in `ps`.

#### Generating images

```python
# Sierpinski triangle — self-similar descending tones
from PIL import Image
img = Image.new("L", (1024, 1024), 0)
px = img.load()
for y in range(1024):
    for x in range(1024):
        px[x, y] = 255 if (x & y) == 0 else 0
img.save("/tmp/sierpinski.png")

# XOR stripes — shifting chord clusters
for y in range(1024):
    for x in range(1024):
        px[x, y] = 255 if (x ^ y) % 32 == 0 else 0
img.save("/tmp/xor.png")
```

---
### SBSynth — Wavetable / Sample Synth

SBSynth is an 8-voice polyphonic synth with two modes: **wavetable** (cycles a loaded audio file as a waveform at note frequency) and **sample** (plays a file at different pitches relative to a root note, rompler-style). Both modes share the same ADSR envelope and Moog ladder filter.

#### Creating and loading

```javascript
let s = wavsynth();

// Load one or more buffers (wavs/ prefix is implicit)
add_buf(s, "waves/sine.wav");       // wavetable mode — best with single-cycle waveforms
add_buf(s, "perc/vocal.wav");       // sample mode — loads any audio file
```

#### Modes

```javascript
set s:mode 0;   // Wavetable: loops the buffer at the note's frequency (default)
set s:mode 1;   // Sample: plays the file at pitches relative to root note
```

#### ADSR Envelope

```javascript
set s:attack  10;    // ms (default 10)
set s:decay   200;   // ms (default 100)
set s:sustain 0.7;   // 0.0–1.0 (default 0.8)
set s:release 300;   // ms (default 200)
```

#### Filter (Moog ladder)

```javascript
set s:cutoff 4000;   // Hz — 18000 = open (default)
set s:q      3.0;    // resonance 1.0–10.0 (default 1.0)
```

#### Sample mode settings

```javascript
set s:root 60;   // MIDI note that plays at 1x speed (default 60 = C4)
set s:loop 0;    // 0 = one-shot (default in sample mode), 1 = loop
```

#### Playing notes

SBSynth is fully polyphonic — trigger chords, arpeggios, or anything:

```javascript
// Single note
note_on(s, 60);

// Chord
note_on(s, 60); note_on(s, 64); note_on(s, 67);

// Scheduled arpeggio over 4 beats
let ref = midi_ref();
let arp = [ref["C4"], ref["E4"], ref["G4"], ref["B4"]];
play_array(s, arp);
```

#### Wavetable morphing (multiple buffers)

Load multiple waveforms and blend between them with `morph`:

```javascript
let s = wavsynth();
add_buf(s, "waves/sine.wav");
add_buf(s, "waves/saw.wav");
add_buf(s, "waves/square.wav");

set s:morph 0.0;   // pure sine
set s:morph 0.5;   // blend sine→saw
set s:morph 1.0;   // pure saw  (when 2 bufs) or square (when 3)

// Automate morph with a slow LFO in a comp
let morph_comp = comp() {
  for {} {
    set s:morph (lfo(0.05));
  }
};
```

#### Sample mode example — vocal stab played chromatically

```javascript
let s = wavsynth();
add_buf(s, "perc/vocal.wav");
set s:mode 1;
set s:root 60;      // sample was recorded at C4
set s:loop 0;       // one-shot
set s:attack  5;
set s:release 400;

// Play a minor chord rooted at the sample's original pitch
note_on(s, 60);
note_on(s, 63);
note_on(s, 67);
```

---
### More information
When you use `ps` you only see an overview of a sound generator. In order to view all parameters and their settings use `info(<sound_generator_name>)` e.g.
```javascript
info(dx);
```

![info dx command](images/infodx.png "info dx output")

```javascript
info(mo);
```
![info mo command](images/infomo.png "info mo output")

---

## 3. Basic Interaction

### Tell me more.


### Playing Notes

```javascript
// Basic syntax
note_on(<instrument_name>, <note_number>);

// e.g.
// With velocity (0-127, default 100)
note_on(dx, 20, vel = 80);

// With duration in midi ticks (default 240, i.e. one 16th note)
note_on(dx, 20, dur = 1000);

// With both
note_on(dx, 20, vel = 120, dur = 2000);
```

### Changing Parameters

Every sound generator has dozens of parameters you can tweak:

```javascript
let drums = drumsynth();

// See all available parameters
info(drums);

// Set a parameter
set drums:bd_vol 1.0;        // Kick volume
set drums:bd_decay 200;      // Kick decay time
set drums:bd_pitch_env_range 12;  // Kick pitch sweep depth (semitones)

// Kick noise transient layer:
set drums:bd_noise_en 1;          // Enable (0=off by default)
set drums:bd_nvol 0.6;            // Noise volume
set drums:bd_ntone 10000;         // Noise filter cutoff (Hz)
set drums:bd_nq 1;                // Noise filter Q

// Kick fast pitch spike (adds laser-style attack transient):
set drums:bd_pitch_env2_range 38; // Semitone spike depth (0=off)
set drums:bd_pitch_env2_attack 1; // Spike attack (ms)
set drums:bd_pitch_env2_decay 8;  // Spike decay (ms) — keep short, 5-15ms

// Kick chirp (exponential freq sweep mixed into attack):
set drums:bd_chirp_en 1;          // Enable
set drums:bd_chirp_start 3000;    // Start frequency (Hz)
set drums:bd_chirp_end 200;       // End frequency (Hz)
set drums:bd_chirp_decay 10;      // Sweep duration (ms)
set drums:bd_chirp_amp 0.316;     // Amplitude (-10dB=0.316, -20dB=0.1)

// Kick FM modulator (Operator-style — modulates carrier frequency):
set drums:bd_mod_en 1;            // Enable
set drums:bd_mod_freq 140;        // Modulator frequency (Hz) — try ratio of carrier
set drums:bd_mod_index 200;       // FM depth in Hz at peak (50=subtle, 2000=aggressive)
set drums:bd_mod_decay 200;       // FM envelope decay (ms) — shorter = punchier attack

// Snare pitch envelope (upward sweep on attack — great for snap and crack):
set drums:sd_pitch_eg_depth 8;    // Semitones of upward pitch sweep (0 = off)
set drums:sd_pitch_eg_decay 25;   // How fast the sweep falls back (ms)

// Snare hi oscillator ratio (inharmonic = more metallic/tense body):
set drums:sd_hi_ratio 2.3;        // Default 2.0; try 2.3/3.5 for SC-style character

// Snare parallel saturation (adds harmonic richness without losing transient):
set drums:sd_psat_en 1;           // Enable
set drums:sd_psat_drive 4.47;     // Pre-gain before tanh (13dB=4.47, higher=more sat)
set drums:sd_psat_blend 0.316;    // Wet blend level (-10dB=0.316, lower=subtler)

// Hi-Hat / Open Hat (hh/oh share the same params, prefix with hh_ or oh_):
// The oscillator bank runs through a BPF (body) then HPF (cut lows).
// BPF resonance (midf_q) is the main tonal knob — higher = more metallic sizzle.
set drums:hh_decay 10;       // Short = closed hat tight snap; try 150-400 for open hat feel
set drums:hh_sqamp 0.5;      // Square bank amplitude
set drums:hh_midf 8000;      // BPF centre (Hz) — shapes the metallic body frequency
set drums:hh_midf_q 3;       // BPF resonance — 1=broad/airy, 5+=tight/metallic ping
set drums:hh_hif 7000;       // HPF cutoff — raises this to thin out the hat
set drums:oh_decay 200;      // Open hat — needs much longer decay than closed
set drums:oh_midf_q 2;       // Open hat often benefits from slightly wider BPF

// Hand Clap — four-voice layered clap (TR-808 style, cp):
// Four noise voices fire in rapid succession. Voice 4 has a long decay
// that creates a natural reverb-like tail, as in the original TR-808.
// cp_vol, cp_pan, cp_nvol, cp_tone, cp_fq and the LFO apply to all four
// voices; only timing, level and envelope differ per voice (cp_v2_* etc).
set drums:cp_tone 1200;      // Band-pass centre (Hz): the clap's colour
set drums:cp_fq 5;           // Band-pass Q 1-10: low = wide/splashy, high = narrow/boxy
set drums:cp_lfo_rate 4;     // Flutter on each voice's level (Hz)
set drums:cp_v2_delay 12;    // Delay before voice 2 fires (ms)
set drums:cp_v2_vol 0.7;     // Volume of voice 2
set drums:cp_v2_attack 15;   // Voice 2 noise envelope attack (ms)
set drums:cp_v2_decay 150;   // Voice 2 noise envelope decay (ms)
set drums:cp_v3_delay 20;    // Delay before voice 3 fires (ms)
set drums:cp_v3_vol 0.6;     // Volume of voice 3
set drums:cp_v3_attack 10;   // Voice 3 noise envelope attack (ms)
set drums:cp_v3_decay 200;   // Voice 3 noise envelope decay (ms)
set drums:cp_v4_delay 30;    // Delay before voice 4 fires (ms)
set drums:cp_v4_vol 0.5;     // Volume of voice 4
set drums:cp_v4_attack 10;   // Voice 4 noise envelope attack (ms)
set drums:cp_v4_decay 400;   // Voice 4 decay — longer = more reverb-like tail

// Sidechain from a specific drum voice (rather than full mix):
add_fx(inst, "sidechain", drums, "bd");  // bd/sd/cp/hh/oh/fm1/fm2/fm3/lz

```

### Working with Presets

```javascript
// List available presets
list_presets(<instrument name>);

// e.g.
list_presets(drums);

// Load a built-in preset
load_preset(drums, "TR909");

// Save your tweaked settings
save_preset(drums, "MY_KICKS");

// Load your custom preset
load_preset(drums, "MY_KICKS");

```

---

## 4. Timing & Sync

SoundB0ard runs on a global clock synced via Ableton Link.

### MIDI Ticks

MIDI ticks are the lingua franca of time in SBShell. One loop — one bar — is always **3840 MIDI ticks** long, regardless of BPM. . Ticks are used in all of the timing-aware functions in the language. `note_on_at(inst, note, tick)` and `note_off_at(inst, note, tick)` schedule note events at an exact offset from when they are evaluated (e.g. immediately from an interactive session, or at `count % 3840` when evaluated in a Computation). `sched(when, start_val, end_val, time_taken, "cmd")` fires a smoothly interpolated automation: `when` is the tick to start, `start_val` and `end_val` are the range to sweep, `time_taken` is how long the sweep lasts in ticks, and `"cmd"` is a command string where `%` is replaced with the current interpolated value on every tick — for example `sched(0, 0.8, 0.2, pp*16, "vol dx %")` schedules immediately (when==0) a `dx` fadeout out over one bar.

### BPM and Tempo

```javascript
// Set tempo (also syncs with other Link-enabled apps)
bpm(120);

// See current BPM via `ps` output.
```

### Beat Divisions and pp

Within SBShell time is addressable in Midi ticks.
One loop, i.e. one bar, is 3840 midi ticks long. No matter what the BPM is, the midi clock will adjust to fill the space.
The most commonly addressed time division is a 16th, and 3840 / 16 = 240. This value is used so often I have it saved as a variable `pp` - 'pulses per'. This variable is set within the `startup.sb` file, which you can view and adjust yourself.

```javascript
// pp = 240 midi ticks (one 16th note)
// pp * 2 = 8th note  (480 ticks)
// pp * 4 = quarter note  (960 ticks)
// pp * 16 = one bar  (3840 ticks)
// (at 120 BPM, pp ≈ 125ms — but pp is always 240 ticks regardless of tempo)

### Scheduling Notes with note_on_at()

// Schedule notes in musical time
note_on_at(drums, 0, 0);        // On the 1
note_on_at(drums, 1, pp * 4);   // Beat 2
note_on_at(drums, 0, pp * 8);   // Beat 3
note_on_at(drums, 1, pp * 12);  // Beat 4
```

While `note_on()` plays immediately, `note_on_at()` schedules notes at specific times:

```javascript
// Syntax: note_on_at(instrument, note, time_in_midi_ticks, vel=, dur=)
note_on_at(drums, 0, 0);           // Now
note_on_at(drums, 1, pp * 4);      // One beat later
note_on_at(drums, 2, pp * 2);      // Half beat later

// With swing (offset timing)
let swing = 15;  // midi_ticks
note_on_at(drums, 2, pp * 1 + swing);
note_on_at(drums, 2, pp * 3 - swing);
```

### Ableton Link

SoundB0ard automatically syncs with other apps via Ableton Link:

---


## 6. Patterns & Arrays

I've found arrays to be the most useful holder for patterns.

```javascript
// manually create an array of vals
let pat = [1, 2, 5, 0];

// access via idx
pat[0]
1

// length of array
len(pat);
4

// first value
head(pat);
1

// rest of array
tail(pat);
[2, 5, 0]

// last value
last(pat);
0

// create an empty array of 16 values
rand_array(16, 0, 0);
[0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0]

// create an range array of 16 values between 0 and 4 inclusive
rand_array(16, 0, 4);
[0, 4, 3, 2,  0, 4, 1, 4,  0, 4, 0, 3,  0, 1, 3, 0]

// a 16 step pattern with 5 hits at random positions
rand_steps(16, 5);
[0, 1, 0, 0,  1, 0, 0, 0,  1, 0, 1, 0,  0, 0, 0, 1]

### Basic Pattern Arrays

```javascript
// 16-step kick pattern (1 = hit, 0 = rest)
let kicks = [1, 0, 0, 0,  0, 0, 1, 0,  0, 0, 0, 0,  1, 0, 0, 0];

// Classic 2 and 4 snare
let snares = [0, 0, 0, 0,  1, 0, 0, 0,  0, 0, 0, 0,  1, 0, 0, 0];

// Hi-hat 8ths
let hats = [1, 0, 1, 0,  1, 0, 1, 0,  1, 0, 1, 0,  1, 0, 1, 0];
```

### Using Patterns in Loops

```javascript
let drums = drumsynth();
let kicks = [1, 0, 0, 0,  0, 0, 1, 0,  0, 0, 0, 0,  1, 0, 0, 0];

for (let i = 0; i < 16; i++) {
    if (kicks[i] == 1) {
      print(kicks[i]);
      note_on_at(drums, 0, i * pp);
    }
}

```

### Velocity Patterns

```javascript
// Human-feeling velocity variations
let vels = [110, 95, 105, 100, 90, 108];
let vx = 0;

for (let i = 0; i < 16; i++) {
  if (kicks[i] == 1) {
    note_on_at(drums, 0, i * pp, vel = vels[vx]);
    vx = incr(vx, 0, len(vels));
  }
}
```

### Timing Offset Patterns (Swing)

```javascript

for (let i = 0; i < 16; i++) {
    let offs = 40;
    if (i % 2 == 0) {
        offs = 0;
    }
    note_on_at(drums, 3, i * pp + offs);
}
```

### Pattern Creation Functions

```javascript
// Euclidean rhythm generator
let pat = bjork(5, 16);  // 5 hits distributed over 16 steps
// Returns: [1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0]

// random kick pattern
rand_beat();

```

---

## 7. Computations (Live Coding)

Computations (`comp()`) allow you to live code rather than working directly in the repl, and allow you to create longer and more complex processes.

I find the best way to work is to have a split terminal screen, with an open SBShell repl on my left, and a text editor (vi) on my right.

 ![SoundB0ard split screen](images/splitscreen.png "splitscreen view")


### Basic Structure

The structure of a Computation is based on Processing and Arduino, wherein you have two functions, a setup() and a run(). Setup creates your environment and runs once, setting inital values, and run() is called once on every loop, i.e. once every 3840 midi ticks at the top of the bar.

Open a file in a text editor and create computations.

```javascript

$ vi SBTraxx/DEMO1.sb

let my_comp = comp()
{
  setup()
  {
    let pat = [1, 0, 1, 0,  1, 0, 1, 0];
    let pidx = 0;
  }
  run()
  {
    print("Pat value:", pat[pidx]);
    pidx = incr(pidx, 0, len(pat));
  }
}

```

Then within your SBShell window, monitor that file:

```javascript
SB#> monitor("SBTraxx/DEMO1.sb");

// now you can run it once:

SB#> my_comp()
Pat value:1
```

Or you can assign it to a process position and it will run continually until you reset the process.
```javascript

SB#> p1 # my_comp
SB#> Pat value:1
Pat value:0
Pat value:1
Pat value:0
```

### Simple Drum Pattern

```javascript
let drums = drumsynth();
load_preset(drums, "TR808");

let kick_comp = comp()
{
  setup()
  {
    let kicks = [1, 0, 0, 0,  0, 0, 1, 0,  0, 0, 0, 0,  1, 0, 0, 0];
  }
  run()
  {
    for (let i = 0; i < 16; i++) {
      if (kicks[i] == 1) {
        note_on_at(drums, 0, i * pp, vel = 100);
      }
    }
  }
}

p2 # kick_comp

```

### Pattern Switching

```javascript
let snare_comp = comp()
{
  setup()
  {
    let s1 = [0, 0, 0, 0,  1, 0, 0, 0,  0, 0, 0, 0,  1, 0, 0, 0];
    let s2 = [0, 0, 0, 0,  1, 0, 0, 1,  0, 0, 0, 0,  1, 0, 0, 0];
    let s3 = [0, 0, 0, 0,  1, 0, 1, 0,  0, 0, 0, 0,  1, 0, 1, 1];
  }
  run()
  {
    let spat = s1;

    # every 4th bar
    if (count % 4 == 3) {
      spat = s2;
    }
    if (count % 8 == 7) {
      spat = s3;
    }

    for (let i = 0; i < 16; i++) {
      if (spat[i] == 1) {
        note_on_at(drums, 1, i * pp, vel = 100 + rand(20));
      }
    }
  }
}
```

### The count Variable

There is a global variable called 'count' which is incremented for every bar. 
You can use this to make decisions over time, using a modulo operation, i.e. every 2nd bar would be `count % 2 == 0` or on the last bar of an 8 bar loop would be `count % 8 == 7`.

```javascript
run()
{
  print("This is bar:", count);

  // Do different things on different bars
  if (count % 8 == 0) {
    print("New 8-bar section!");
  }

  if (count == 16) {
    // drop the beat
  }
}
```

To keep track of where you are without filling the screen, use `log()` instead of
`print()`. It takes the same arguments, but shows the text at the end of the status
bar at the bottom of the terminal, updated in place:

```javascript
run()
{
  log("bar:", count, " of8:", count % 8 + 1);
}

// status bar:
// [ vol:1.00 midi:off ws:off cpu:26% ::130.0 BPM  1.4  [███▌░░░░░░░░░░░░]  bar:17 of8:2 ]
```

`log()` with no arguments clears it. Long text is cut to fit the terminal width.

### Randomization and Evolution

```javascript
let evolving_comp = comp()
{
  setup()
  {
    let base_pattern = [1, 0, 0, 0,  1, 0, 0, 0];
    let variation = 0;
  }
  run()
  {
    // Every 4 bars, add more randomness
    if (count % 4 == 0) {
      variation = variation + 5;
    }

    for (let i = 0; i < 16; i++) {
      if (base_pattern[i % 8] == 1) {
        // Randomly offset timing
        let offset = rand(variation) - variation/2;
        note_on_at(drums, 0, i * pp + offset);
      }
    }
  }
}
```

---

## 8. Mixing & Routing

### Volume and Panning

```javascript
let drums = drumsynth();
let bass = fmsynth();
let pad = subsynth();

// Set volumes (0.0 to 1.0+)
vol drums 0.9;
vol bass 0.7;
vol pad 0.4;

// Pan in stereo field (-1.0 = left, 0 = center, 1.0 = right)
pan drums 0.0;    // Center
pan bass -0.3;    // Slightly left
pan pad 0.4;      // Right
```

### Mixer FX Sends

Route individual generators into the mixer-level delay, reverb, or DJ EQ (slot 2, still named `"distort"`). Note the argument order: `send` takes the effect first, `set_send` takes the generator first.

```javascript
send("delay", dx)             // send dx to delay at default level (0.4)
send("reverb", dx, 0.8)       // send dx to reverb at 80%
send("reverb", [dx, sbdrum])  // send several generators at once
send("distort", dx, 0.5)      // send dx to mixer slot 2 (DJ EQ) at 50%

set_send(dx, "delay", 0.6)    // update dx delay send level to 60%
set_send(dx, "reverb", 0.0)   // remove dx from reverb send
```

`set_send` accepts `"delay"/"dly"`, `"reverb"/"rev"`, `"distort"/"dst"` or `0/1/2`.

`ps` shows each generator's active sends under its entry:

```
dx = FmSynth(OCWARF2) vol:0.80 pan:0.00 algo:0
     sends: dly:0.40 rev:0.80
```

The `ps` header also shows a `sends:` sub-line under each mixer FX listing which generators route to it and at what level.

### Crossfader

The mixer has a DJ-style crossfader. Put generators on its left or right side, then fade between the sides.

```javascript
xassign(0, dx);                    // dx on the left side
xassign(1, [lp, sbdrum]);          // several generators on the right
xremove(1, sbdrum);                // take one off a side again
set mixer:xfader:fade_tics 3840;   // fades take one bar (default 1 tick: instant)
xfade(1);                          // fade to the right: dx fades out, lp in
xfade(0, at=3840 * 4);             // in 4 bars, fade back to the left
set mixer:xfader:xpos 0;           // or move to any position, -1 (left) to 1 (right)
xclear();                          // take everything off the crossfader
```

- **One side each:** a generator can only be on one side; assigning it to the other side is refused.
- **Unassigned generators:** anything not on either side plays as normal.
- **Constant power:** the fader starts in the centre, where both sides play at about 70%, so a fade doesn't dip in the middle.
- **Help:** `help xfader` shows all of this in sbshell.
- **`ps`** shows the crossfader as `[ dx ] <------I------> [ lp ]` with its position and fade time.

### Spectrum Analysis

`spectrum(gen, bands)` takes a snapshot of what a sound generator is playing right now and returns its frequency content as an array of levels from 0.0 to 1.0, lowest frequencies first. Use it to drive other parameters from the music, e.g. push a delay's feedback up when the loop gets bright.

```javascript
let s = spectrum(per, 8);   // [low ... high], each 0.0-1.0
print(s);
```

- `bands` is 8, 16 or 32 (default 16). Bands are log-spaced from about 86 Hz to 22 kHz, so each band covers roughly the same musical range.
- Each level is the loudest frequency in that band: -60 dB or quieter is 0, a full-scale tone is 1.
- It analyses the last 512 samples (about 12 ms), so it reacts to whatever is sounding at that instant. Low frequencies are coarse at this size: the bottom band starts around 86 Hz.
- Returns all zeros if audio isn't running.

Call it from a computation to update a control once per bar:

```javascript
let follow = comp()
{
  setup()
  {
  }
  run()
  {
    let s = spectrum(per, 8);
    set mixer:delay:fb 20 + s[6] * 60;   // brighter loop -> longer delay tail
  }
}
p5 # follow;
```

To see the spectrum, draw it with `draw_array` (see [Signal Visualization](#12-signal-visualization)). This comp redraws an 8-row analyzer pinned to the top of the terminal once per bar:

```javascript
let analyzer = comp()
{
  setup()
  {
  }
  run()
  {
    draw_array(spectrum(per, 16), 8, "per", row=1);
  }
}
p6 # analyzer;
```

#### Watching spectrum() in jsEQ

Every `spectrum()` call also sends its result to any client connected to SoundB0ard's websocket server (port 8080), such as [jsEQ](https://github.com/sideb0ard/jsEQ). jsEQ shows them in its **spectrum() calls** panel under the oscilloscope, with one lane per sound generator. Each lane shows the latest bands with peak-hold markers and the starting frequency of each band, and fades out when no new results have arrived for a few seconds.

This works whether or not `websock(true)` is on: that only controls the audio stream (see [Browser Visualizer — jsEQ over WebSocket](#browser-visualizer--jseq-over-websocket) for setup). Nothing is sent when no client is connected.

Each result is a JSON text frame (the audio stream uses binary frames, so clients can tell them apart):

```json
{"type":"spectrum","gen":"per","id":3,
 "bands":[0.412,0.880,...],
 "band_hz":[[86,172],[172,258],...]}
```

`gen` is the generator's variable name, `bands` is the same array `spectrum()` returned, and `band_hz` is each band's frequency range (low inclusive, high exclusive).

### Process IDs and Pattern Assignment

When you start computations, assign them to process IDs (p1-p99) to control them:

```javascript
let kick_comp = comp() { /* ... */ }
let snare_comp = comp() { /* ... */ }
let hats_comp = comp() { /* ... */ }

// Assign to processes
p31 # kick_comp;   // Start on process 31
p32 # snare_comp;  // Start on process 32
p33 # hats_comp;   // Start on process 33

// Stop a process
p32 # "";          // Stop snares

// Restart it
p32 # snare_comp;  // Bring snares back
```

### Command Processes (`<`)

A `<` process runs a command string on a timer, replacing `%` with a value. It's a quick way to automate a parameter without writing a computation:

```javascript
p1 < <timer> <bars> "<values>" "<command with %>"
```

| Timer | Values | Behaviour |
|---|---|---|
| `osc` | `"start end"` | Sweeps from start to end over `bars`, then back again, forever |
| `ramp` | `"start end"` | Sweeps from start to end over `bars`, then holds at end |
| `over` | `"start end"` | Sweeps from start to end over `bars`, then jumps back to start and repeats |
| `every` | `"v1 v2 ..."` | Runs the command once every `bars` bars, at the top of the bar, cycling through the values |

```javascript
p1 < osc 8 "0.1 0.6" "vol hh %";            // hats breathe in and out
p2 < ramp 16 "0 0.8" "global_reverb %";     // slow reverb build
p3 < every 3 "1" "set per:stutter %";       // stutter the loop every 3rd bar
p4 < every 2 "1 2" "set per:pitch %";       // alternate pitch 1, 2, 1, 2... every 2 bars
```

`osc`, `ramp` and `over` send the command on every MIDI tick, so they suit continuous parameters like volume, pan or filter cutoff. `every` fires once per N bars, so use it for one-shot actions like `stutter`, `scramble` or switching values. A new process starts at the top of the next bar, and `every` fires on that first bar. Stop a process with `p1 $ "";`.

### Master Arrangement Computation

```javascript
let main_comp = comp()
{
  setup()
  {
    let bar = 0;
  }
  run()
  {
    // Build up arrangement over time
    if (bar == 0) {
      p31 # kick_comp;
      p32 # snare_comp;
    }
    if (bar == 4) {
      p33 # hats_comp;
    }
    if (bar == 8) {
      p34 # bass_comp;
    }
    if (bar == 16) {
      // Drop everything except kick
      p32 # "";
      p33 # "";
      p34 # "";
    }
    if (bar == 20) {
      // Bring it all back
      p32 # snare_comp;
      p33 # hats_comp;
      p34 # bass_comp;
    }

    print("Section bar:", bar);
    bar++;
  }
}
```

---

## MIDI Controller & Recording

SoundB0ard has full MIDI input support: play instruments live from a keyboard, record what you play, and convert the recording into arrays for use in patterns.

### Setup

```javascript
midi_init()          // open first available MIDI device
midi_assign(dx)      // route incoming notes to generator dx
midi_print()         // toggle printing of all incoming MIDI events (debug)
```

### CC Mapping

Bind any MIDI CC to a generator parameter:

```javascript
midi_map(74, "cutoff")   // CC74 controls filter cutoff
midi_map()               // no args: print current mappings
```

### Recording

```javascript
midi_bars(2)     // set recording length in bars (default 2)
midi_rec()       // start recording — loop auto-enables so you hear playback while recording
```

While in record mode the prompt changes to `⏺ REC>` and a flashing dot appears in the status bar.

**Keyboard shortcuts:**
| Key | Action |
|-----|--------|
| `SPACE` | Toggle recording on/off |
| `` ` `` or `ESC` | Exit record/loop mode, return to normal prompt |

```javascript
midi_loop()      // toggle looped playback
midi_stop()      // stop playback entirely
midi_reset()     // clear recording buffer
```

### Quantize

```javascript
midi_quantize(16)     // snap all recorded notes to 16th-note grid
midi_fix(m)           // hard-snap a MidiArray to 8th-note grid
```

### Extracting Data

```javascript
let m = midi_dump()        // get full recording (all bars) as MidiArray

let arr = midi2array(m)    // convert to [notes_arrays, durs_arrays]
                           // arr[0] = array of per-bar note arrays
                           // arr[1] = array of per-bar duration arrays

let bar0_notes = arr[0][0] // 16-element note array for bar 0 (0 = rest)
let bar0_durs  = arr[1][0] // 16-element duration array for bar 0 (ticks)

midi_at(m, 0)              // MIDI note number at bar 0
```

### Conversion Utilities

```javascript
midi2note(60)   // → "C4"
midi2freq(60)   // → 261.63
freq2midi(440)  // → 69
midi_ref()      // print full note-name reference table
```

### Full Workflow Example

```javascript
midi_init()
let dx = fmsynth()
midi_assign(dx)          // play dx from keyboard

midi_bars(2)             // 2-bar loop (default)
midi_rec()               // start — SPACE toggles rec, ` / ESC to exit

midi_quantize(16)        // snap to 16ths

let m = midi_dump()
let arr = midi2array(m)
let notes = arr[0][0]    // extract bar 0 note pattern
let durs  = arr[1][0]    // extract bar 0 duration pattern
```

---

## 9. Effects

There are a number of FX that can be added to each sound generator, and there are also 3 mixer level FX that can routed to.

### Adding Effects to Sound Generators

Use the `add_fx(<soundgenerator name>, "<fx_name>")` command to add effects to any instrument:

```javascript

add_fx(sbdrum, "distort");

add_fx(dx, "delay");
add_fx(dx, "reverb");

// view the effects under the soundgenerator when you view `ps`:

ps
dx = FmSynth(mo_jazz) vol:0.80 pan:0.00 algo:7
     fx0 Delay! ms:23 fb:0 rat:0 mx:0.5 mode:norm sync:0 sync_len:1/16
     fx1 Reverb! predelayms:40 reverbtime:100 wetmx:20

// you can address any parameter via the syntax <soundgenerator_name>:fx<num>:<param_name>
// e.g. 

set dx:fx0:ms 10;
set dx:fx1:predelayms 100;

// Multiple effects process in order
```

### Clearing Effects

`clear_fx` removes all effects from one or more sound generators, so the next `add_fx` is `fx0` again. With no arguments it clears every sound generator.

```javascript
clear_fx(dx);         // just dx
clear_fx(dx, dx3);    // several at once
clear_fx();           // every sound generator
```

Effects are numbered in the order they were added, so `set dx:fx2:freq` only points at the right effect if `dx` had nothing on it before. When you load one track after another in a live set, or `monitor()` re-runs `init()` every time you save, effects from earlier runs pile up and shift the numbers. Start each track's `init()` with `clear_fx` to keep the numbering predictable:

```javascript
let init = fn()
{
  clear_fx(dx, dx3);
  add_fx(dx, "delay");    // dx:fx0
  add_fx(dx, "reverb");   // dx:fx1
  add_fx(dx, "filter");   // dx:fx2
  set dx:fx2:freq 80;
}
```

Only clear the instruments the track sets up itself: anything from the previous track that is still playing keeps its effects.


---

## Saturation & Distortion

### distort - Multi-Mode Distortion

```javascript
add_fx(inst, "distort");
set inst:fx0:mode 0-3;         // Algorithm selection
set inst:fx0:threshold 0.01-1.0;  // Clipping point
set inst:fx0:drive 1.0-10.0;   // Input gain
```

**Modes:**
- **0: HARD_CLIP** - Brick wall limiter (classic)
- **1: SOFT_CLIP** - Smooth tanh saturation
- **2: TUBE** - Asymmetric tube warmth
- **3: FOLDBACK** - Wavefold/foldback distortion

### waveshape - Arctan Waveshaper

```javascript
add_fx(inst, "waveshape");
set inst:fx0:k_pos 0.1-20;     // Positive curve shaping
set inst:fx0:k_neg 0.1-20;     // Negative curve shaping
set inst:fx0:stages 1-10;      // Number of stages
set inst:fx0:invert 0-1;       // Invert alternate stages
```

---

## Degradation / Lo-Fi

### lofi - LoFi Crusher

```javascript
add_fx(inst, "lofi");  // Also: bitcrush, decimate, lofi_crusher
set inst:fx0:bitdepth 1-16;           // Bit depth
set inst:fx0:sample_hold 0.0-1.0;  // Sample rate
set inst:fx0:destruct 0.0-1.0;        // Destruction amount
```

**Examples:**
- Vintage lo-fi: `bitdepth=12, sample_hold=0.9, destruct=0.0`
- Extreme crush: `bitdepth=3, sample_hold=0.2, destruct=0.8`

---

## Time-Based Effects

### delay - Stereo Delay

```javascript
add_fx(inst, "delay");
set inst:fx0:ms 1-10000; 
set inst:fx0:fb 0-100;
set inst:fx0:rat 0.1-0.9;
set inst:fx0:mx 0.0-1.0;      // Wet/dry mix
set inst:fx0:mode 0;
set inst:fx0:sync 1;
set inst:fx0:sync_len 1;
```

### moddelay - Modulated Delay

Chorus/flanger effects via modulated delay time.

```javascript
add_fx(inst, "moddelay");
set inst:moddelay_time 0-1000;         // Base delay (ms)
set inst:moddelay_feedback 0-99;       // Feedback %
set inst:moddelay_mod_depth 0-100;     // Modulation depth
set inst:moddelay_mod_rate 0.0-20.0;   // Modulation rate (Hz)
```

### reverb - Reverb

```javascript
add_fx(inst, "reverb");
set inst:reverb_roomsize 0.0-1.0;   // Room size
set inst:reverb_damping 0.0-1.0;    // HF damping
set inst:reverb_wet 0.0-1.0;        // Wet/dry mix
set inst:reverb_width 0.0-1.0;      // Stereo width
```

### transverb - Transverb

Advanced delay/reverb hybrid.

```javascript
add_fx(inst, "transverb");
set inst:transverb_time 0-2000;        // Delay time (ms)
set inst:transverb_feedback 0-99;      // Feedback %
set inst:transverb_diffusion 0.0-1.0;  // Diffusion amount
```

---

## Creative / Experimental

### sculptor - Waveform Sculptor

Landmark-based waveform manipulation for creative sound design.

```javascript
add_fx(inst, "sculptor");  // Also: geometer, waveform_sculptor
set inst:waveform_sculptor_window_size 256-4096;      // Window size
set inst:waveform_sculptor_landmark_style 0-4;        // Detection method
set inst:waveform_sculptor_interp_style 0-5;          // Recreation method
set inst:waveform_sculptor_wet_mix 0.0-1.0;           // Wet/dry
```

**Landmark Styles:**
- 0: ExtNCross (extremities & zero-crossings)
- 1: Span (amplitude-based)
- 2: DyDx (derivative/slope)
- 3: Freq (regular frequency)
- 4: Random

**Interpolation Styles:**
- 0: Polygon (straight lines, lo-fi)
- 1: Wrongygon (backwards, harsh)
- 2: Sing (sine waves, tonal)
- 3: Reversi (reverse intervals)
- 4: Smoothie (smooth curves)
- 5: Pulse (just pulses)

### diffuser - Diffuser
Multi-stage diffusion/blur/reverb hybrid.

```javascript
add_fx(inst, "diffuser");  // Also: nnirror
set inst:diffuser_wet 0.0-1.0;        // Wet/dry mix
set inst:diffuser_size 0.0-1.0;       // Size/length
set inst:diffuser_feedback 0.0-1.0;   // Feedback
set inst:diffuser_unison 0.0-1.0;     // Unison voices
set inst:diffuser_diffuse0 0.0-1.0;   // Diffusion stage 1
set inst:diffuser_diffuse1 0.0-1.0;   // Diffusion stage 2
set inst:diffuser_diffuse2 0.0-1.0;   // Diffusion stage 3
set inst:diffuser_diffuse3 0.0-1.0;   // Diffusion stage 4
```

### resonator - Tuned Comb Resonator

A comb filter tuned to a MIDI note: whatever goes through it rings at that
pitch and its harmonics. Drums turn tuned and metallic, noise becomes a
plucked/bowed tone, and pads pick up a drone in key. Also available as `"comb"`.

```javascript
add_fx(inst, "resonator");
set inst:fx0:note 57;      // MIDI note to ring at (fractional ok), default 57 (A, 220Hz)
set inst:fx0:decay 1.0;    // Ring time in seconds, 0.01-30
set inst:fx0:damp 0.2;     // 0 = bright/metallic, 1 = dark/muted
set inst:fx0:mx 0.5;       // Wet/dry mix
set inst:fx0:glide 5;      // ms to slide to a new note (min 1ms, so changes don't click)
set inst:fx0:spread 0;     // Right channel detune in cents, for stereo width
```

`damp` is relative to the note, so it sounds the same at any pitch. At high
`damp` with a long `decay` the ring comes out shorter than `decay` (like a muted
string). Levels are balanced for drums/noise; a held note that lands right on the
resonance gets louder, and the wet signal is soft-limited so it can't blow up.

**Examples:**

```javascript
// Tuned drums: kick and snare ring at the root of the key
add_fx(sbdrum, "resonator");
set sbdrum:fx0:note 45;    // A
set sbdrum:fx0:decay 0.6;
set sbdrum:fx0:mx 0.4;

// Step a pad's resonance through the key, one note per bar
let res_notes = notes_in_key(57, 1);   // A natural minor
add_fx(dx, "resonator");               // dx's fx0
let res_comp = comp()
{
  setup()
  {
    let rx = 0;
  }
  run()
  {
    set dx:fx0:note res_notes[rx];
    rx = incr(rx, 0, len(res_notes));
  }
}
p1 # res_comp
```

---

## Dynamics

### compressor - Compressor/Limiter

```javascript
add_fx(inst, "compressor");
set inst:compressor_threshold -60-0;      // Threshold (dB)
set inst:compressor_ratio 1.0-20.0;       // Compression ratio
set inst:compressor_attack 0.1-500;       // Attack (ms)
set inst:compressor_release 10-5000;      // Release (ms)
set inst:compressor_knee_width 0-20;      // Knee width (dB)
```

---

## Filters

### filter - Basic Filter

```javascript
add_fx(inst, filter);
set inst:basicfilter_cutoff 20-20000;    // Cutoff (Hz)
set inst:basicfilter_resonance 0.0-10.0;  // Resonance/Q
```

### modfilter - Modulated Filter

Filter with LFO modulation.

```javascript
add_fx(inst, modfilter);
set inst:modfilter_cutoff 20-20000;       // Base cutoff (Hz)
set inst:modfilter_resonance 0.0-10.0;    // Resonance/Q
set inst:modfilter_mod_depth 0-5000;      // Modulation depth (Hz)
set inst:modfilter_mod_rate 0.0-20.0;     // Modulation rate (Hz)
```

### djeq - DJ-Style 2-Band EQ

A classic DJ mixer EQ: a high-pass filter on the low end and a low-pass filter on the high end. Both bands start fully open (no filtering). Raise `lo` to cut bass; lower `hi` to cut treble. Useful for live filtering, transitions, and layering.

```javascript
add_fx(inst, "djeq");

// lo: HPF cutoff — default 80Hz (wide open, bass passes through)
// Raise this to roll off bass:
set inst:fx0:lo 500;    // Cut sub and bass frequencies
set inst:fx0:lo 2000;   // Aggressive bass cut

// hi: LPF cutoff — default 18000Hz (wide open, treble passes through)
// Lower this to roll off treble:
set inst:fx0:hi 8000;   // Gentle treble cut
set inst:fx0:hi 2000;   // Dark/filtered sound
```

**Examples:**

```javascript
// Filter a drum bus for a build-up/drop
add_fx(sbdrum, "djeq");
set sbdrum:fx0:lo 80;      // Open (full bass)
set sbdrum:fx0:hi 18000;   // Open (full treble)

// Automate a low cut sweeping in over 4 bars for a breakdown
sched(0, 80, 2000, pp*64, "set sbdrum:fx0:lo %");

// Quick mid-only filter (cut both bass and treble)
set sbdrum:fx0:lo 400;
set sbdrum:fx0:hi 6000;

// Use from a comp to filter on specific bars
let eq_comp = comp()
{
  setup()
  {
    add_fx(sbdrum, "djeq");
  }
  run()
  {
    // Open on bar 1, filtered breakdown on bar 5
    if (count % 8 == 0) {
      set sbdrum:fx0:lo 80;
      set sbdrum:fx0:hi 18000;
    }
    if (count % 8 == 4) {
      set sbdrum:fx0:lo 600;
      set sbdrum:fx0:hi 5000;
    }
  }
}
```

---

## Effect Chains

Multiple effects are processed in the order they're added:

```javascript
let lead = fmsynth();
add_fx(lead, "distort");      // 1st: Distortion
add_fx(lead, "moddelay");     // 2nd: Modulated delay
add_fx(lead, "reverb");       // 3rd: Reverb

```

### Global Sends

Global sends route the entire dry mix into the mixer-level reverb and delay — on top of any per-generator sends. Use them for whole-mix effects like a big reverb wash or a feedback swell.

```javascript
global_reverb(0.5)       // send 50% of dry mix into global reverb (0.0-1.0)
global_delay(0.3)        // send 30% of dry mix into global delay (0.0-1.0)
global_distort(0.2)      // send 20% of dry mix into global distortion (0.0-1.0)
global_reverb_fb(0.6)    // feed reverb output back into reverb (0.0-0.98)
global_delay_fb(0.5)     // feed delay output back into delay (0.0-0.98)
global_distort_fb(0.4)   // feed distort output back into distort (0.0-0.98)
```

`ps` shows all active global sends and per-FX routing in the header block.

Feedback adds a blooming, self-reinforcing tail — keep it below 0.98 to avoid runaway buildup. Setting both send and feedback to 0 turns the global send off silently.

**Reverb swoosh effect** — slowly pull everything into a reverb cloud and back:

```javascript
sched(0,      0.0, 1.0, pp*32, "global_reverb %")   // fade in over 2 bars
global_reverb_fb(0.65)                               // bloom the tail
sched(pp*32,  1.0, 0.0, pp*32, "global_reverb %")   // fade back out
global_reverb_fb(0.0)                                // clean tail
```

### Master Compressor

A compressor on the final mix: after the send FX (delay, reverb, EQ) come back in, and before master volume, so `mvol` fades don't change how hard it works. It's off by default, so existing tracks sound the same until you switch it on, and it switches on and off without a click.

```javascript
set mixer:comp:on 1;           // on / off
set mixer:comp:threshold -12;  // dB where it starts working (-60 to 0)
set mixer:comp:ratio 2;        // 1-20
set mixer:comp:attack 10;      // ms, 0.1-100
set mixer:comp:release 150;    // ms, 10-2000
set mixer:comp:knee 6;         // dB of soft knee, 0-24 (0 = hard knee)
set mixer:comp:makeup 3;       // dB of gain after compression, 0-24
set mixer:comp:mix 1;          // dry/wet 0-1: below 1 is parallel compression
```

The values shown are the defaults, apart from `on` (off) and `makeup` (0). `set mixer:compressor:<param>` works too.

It's stereo-linked: it listens to whichever side is louder and turns both sides down by the same amount, so the stereo image doesn't move. `ps` shows its settings and the live gain reduction (`GR`) in the mixer header.

Some starting points:

- **Glue**: ratio 2, threshold so GR sits around -1 to -3 dB, attack 10-30 ms (lets the start of drum hits through), release 100-200 ms, makeup to match the level with it off.
- **Pumping**: ratio 4-8, attack 1-5 ms, release 200-400 ms, threshold low enough that the kick pulls everything down. Set the release so it recovers just before the next beat.
- **Parallel ("New York")**: ratio 8+, fast attack, lots of GR, then `mix` 0.3-0.5. You get the density of heavy compression with the hits still punching through.

All parameters take `at=` like any other `set`, and `sched` works too, e.g. `sched(0, -6, -24, 3840*4, "set mixer:comp:threshold %")` to squash the mix harder over 4 bars.

---

## 10. Control Flow & Programming

SoundB0ard has a full programming language built in.

### Variables

```javascript
// Declare with let
let x = 5;
let name = "kick";
let pattern = [1, 0, 1, 0];

// Variable scope:
// - Top-level: global, persists across commands
// - Inside setup(): persists for that computation
// - Inside run(): local to that bar
```

**Reserved words:** Don't use keywords (let, if, for, etc.) or process IDs (p1, p2, p31, etc.) as variable names!

### Conditionals

```javascript
if (count % 4 == 0) {
  print("New 4-bar section");
}

if (count < 8) {
  // Intro
} else if (count < 16) {
  // Verse
} else {
  // Chorus
}
```

### Loops

```javascript
// For loop
for (let i = 0; i < 16; i++) {
  note_on_at(drums, 2, i * pp);
}

```

### Useful Built-in Functions

```javascript
// Random
rand(10);           // Random 0-9
rand(20) - 10;      // Random -10 to 9

// Increment with wrapping
let x = 0;
x = incr(x, 0, 5);  // Increments 0->1->2->3->4->0->1...

// Decrement with wrapping
let offset = 0;
offset = rincr(offset, -40, 40);  // Decrements, wrapping at min

// Drunk walk (+1 or -1 randomly, with wrapping)
offset = dincr(offset, -40, 40);

// Array operations
len(array);         // Length
push(arr, val);     // Add element
min(a, b);          // Minimum
max(a, b);          // Maximum

// Euclidean rhythms
bjork(5, 16);       // 5 hits over 16 steps

// L-system sequence expansion
lsys_expand(axiom, rules, generations);
```

### L-system Arpeggiator

`lsys_expand(axiom, rules, generations)` generates a melodic sequence using a Lindenmayer system — a rewriting system that recursively expands symbols according to production rules. Each generation multiplies the length by the rule width, producing self-similar sequences that feel varied without being random.

- **axiom** — starting array of symbol integers (note indices into a chord or scale array)
- **rules** — array of arrays; `rules[i]` is the expansion for symbol `i`
- **generations** — how many times to apply the rules (3–4 is typical; capped at 6)
- **returns** — flat array of ints; use `% len(seq)` to fit any bar length

```javascript
// Build a Cmaj9 chord — 5 notes gives the richest L-system variety
let notes = notes_in_chord(48, 36, 5);  // [C3, E3, G3, B3, D4]
// indices:                                  0    1    2    3    4

// Rules: each index expands to a 3-note subsequence
let rules = [
  [0, 2, 4],   // root  → root, 5th, 9th
  [1, 3, 0],   // 3rd   → 3rd, 7th, root
  [2, 4, 1],   // 5th   → 5th, 9th, 3rd
  [3, 0, 2],   // 7th   → 7th, root, 5th
  [4, 1, 3],   // 9th   → 9th, 3rd, 7th
];

// Gen 3 → 27 notes; gen 4 → 81 notes
let seq = lsys_expand([0], rules, 3);

let arp = comp() {
  setup() {
    let rate = pp;   // 16th notes — try pp*2 for 8ths
  }
  run() {
    for (let i = 0; i < 16; i++) {
      note_on_at(dx, notes[seq[i % len(seq)]], i * rate, dur=180);
    }
  }
}
p1 # arp;
```

**Variations:**

```javascript
// Start from two notes — expands more rapidly
let seq = lsys_expand([0, 4], rules, 3);

// Change chord each bar — same structure, new pitches
run() {
  let notes = notes_in_chord(48 + (count % 4) * 5, 36, 5);
  for (let i = 0; i < 16; i++) {
    note_on_at(dx, notes[seq[i % len(seq)]], i * pp, dur=160);
  }
}

// 8th-note arp over 2 bars
for (let i = 0; i < 16; i++) {
  note_on_at(dx, notes[seq[i % len(seq)]], i * pp * 2, dur=350);
}
```

**Tips:**
- More chord tones = richer rules. 9th chords (mod=5) give 5 symbols; triads give 3.
- Rules with wider expansions (4 notes each) grow faster — gen 3 gives 64 notes.
- `seq` is just an array — reuse it for velocity or parameter automation, not just pitch.

### Debugging

```javascript
// Print to console
print("Value:", x);
print("Bar:", count, "Pattern:", pattern);

// Check instrument state
info(drums);

```

---

## 11. Phasors & Signal Routing

A **phasor** is a cyclic ramp signal that counts from 0.0 to 1.0 over a fixed number of MIDI ticks, then wraps back to 0 and repeats. It's the core primitive for LFO-style automation, sub-oscillators, and rhythmically synced parameter sweeps.

### Creating a Phasor

```
let ph = phasor(steps);
```

`steps` is the cycle length in MIDI ticks. At the default resolution (PPBAR = 3840 ticks per bar):

| `steps` | Speed |
|---------|-------|
| `3840`  | One bar |
| `1920`  | Half bar |
| `960`   | Quarter bar (one beat at 120 bpm) |
| `7680`  | Two bars |
| `3840 * 1.5` | Dotted bar |

Phasors created in `setup()` persist for the lifetime of the comp. Phasors created in `run()` reset each bar.

### Reading a Phasor

Call `signal_from(ph)` inside a scheduled for loop to read the phase value at each tick:

```
comp my_comp {
  setup() {
    let ph = phasor(3840);
  }
  run() {
    for i in range(0, pplooplen) {
      let sig = signal_from(ph);
      set sbs:morph sig at=i;         // automate morph from 0→1 each bar
    }
  }
}
```

### Retuning a Phasor

```
change_steps(ph, new_steps);
```

Changes the cycle length without resetting the phase — useful for live tempo changes or harmonic retuning:

```
change_steps(ph, 3840 * 2);    // slow to 2-bar cycle
change_steps(ph, 3840 / 3);    // speed up to 1/3 bar
```

### Resetting a Phasor

```
reset(ph);                      // snap phase back to 0.0
```

### Ramp Helpers

These are defined in `startup.sb`, so they're always available. Call each one in `setup()`: every call returns a new, independent function that keeps its own state across every `run()` call.

#### `ramp_rate()` — A Ramp at a Different Speed

Returns `fn(ramp, rate)`: a new 0→1 ramp running `rate` times as fast as the input ramp. Each tick it adds the input's movement (from `ramp_slope`) times `rate` to its own phase, and wraps at 1. That wrap is the trigger event. Its phase carries across bar boundaries, and the rate can change on every call (see the FM example below).

| rate | cycles/bar | ticks/cycle | effect |
|------|-----------|-------------|--------|
| `3` | 3 | 1280 | 3 evenly-spaced triggers |
| `5` | 5 | 768 | 5 even triggers |
| `8/3` | 2.67 | 1440 | phase drifts — pattern repeats every 3 bars |
| `0.5` | 0.5 | 7680 | one cycle every 2 bars |

Non-integer rates (e.g. `8/3`) produce patterns that shift across consecutive bars before repeating. This gives euclidean-like rhythmic variation without a discrete grid.

```javascript
let sub1 = ramp_rate();   // each call is independent
let sub2 = ramp_rate();
// inside run() for loop:
let s1 = sub1(r, 3);      // 3 even triggers per bar
let s2 = sub2(r, 8/3);    // ~2.67/bar, evolves over 3 bars
```

Pass `NULL` as the ramp to reset its phase to 0: `sub1(NULL, 1);`

#### `wrap_trigger()` — Fire Once Per Cycle

Returns `fn(ramp)`: `true` once per cycle, at the moment the ramp wraps from ~1.0 back to ~0.0. It looks for a jump bigger than half the ramp's range, which only happens on a wrap. Combine it with `ramp_rate` to fire notes at any rhythmic subdivision.

```javascript
let hit = wrap_trigger();
if (hit(s1)) { note_on_at(sg, 60, i, vel=80, dur=120); }
```

#### `ramp_slope()` — How Fast a Ramp Is Moving

Returns `fn(ramp)`: how much the ramp moved since the last call. Normally that's ~`1/steps` per tick (e.g. ~0.00026 for a 3840-tick phasor). When the ramp wraps from 1.0 to 0.0 you get a small positive value instead of a large negative spike. `ramp_rate` uses it internally.

```javascript
let slope = ramp_slope();
let ds = slope(sig);   // ~0.00026/tick
```

#### Old Names

Older tracks use the previous names, which still work:

| Old | New | Note |
|---|---|---|
| `ramp_div_factory()` | `ramp_rate()` | The old ratio *divides* the speed: `1/3` = 3 per bar, `3/8` = ~2.67. `ramp_rate` multiplies: `3`, `8/3`. |
| `ramp2trigger_factory()` | `wrap_trigger()` | Same behaviour |
| `ramp2slope_factory()` | `ramp_slope()` | Same behaviour |

### Multiple Harmonic Phasors

Phasors at integer ratios of a base period create harmonic relationships. Pass the ratio as a multiplier to `phasor()`:

```
let base = 3840;
let ph1 = phasor(base);              // fundamental
let ph2 = phasor(base * 2/3);        // 3/2 ratio (perfect fifth relationship)
let ph3 = phasor(base / 2);          // octave (double speed)
```

### Using Phasors for Panning

Read multiple phasors in a for loop and fan notes across the stereo field:

```
comp stereo_spread {
  setup() {
    let phs = [phasor(3840), phasor(1920), phasor(960)];
  }
  run() {
    for i in range(0, pplooplen) {
      let sig = signal_from(phs[0]);
      pan sbs sig * 2 - 1 at=i;       // -1.0 to +1.0
    }
  }
}
```

### Phasor Visualization

Combine with `draw_plot` to see the signal live:

```
for i in range(0, pplooplen) {
  let sig = signal_from(ph);
  draw_plot(sig, 80, "ph", at=i, row=1);
}
```

---

## 12. Signal Visualization

SoundB0ard has four built-in functions for visualizing signals and values in the terminal in real time: `draw_bar` (horizontal bar graph), `draw_plot` (rolling sparkline), `draw_array` (bar chart of a whole array) and `draw_graph` (line graph of a whole array). All of them update in place without scrolling, and can be scheduled tick-accurately inside for loops using `at=`. There's also `freqview()`, a full-screen live spectrum analyser for the studio. Type `help viz` in Sbsh for a quick reference.

### draw_bar — Horizontal Bar Graph

Renders a coloured bar proportional to a value between 0.0 and 1.0. Green below 0.5, yellow below 0.8, red at 0.8+.

```javascript
// Immediate — updates in place on the current line
draw_bar(val);                             // Minimal
draw_bar(val, 60, "vol");                  // Width 60, labelled "vol"

// Scheduled — fire at tick i inside a for loop
for (let i = 0; i < pplooplen; i++) {
  let v = signal_from(my_phasor);
  draw_bar(v, 80, "ramp", at = i);
}
```

### draw_plot — Rolling Sparkline

Maintains a rolling buffer per label and renders it as a Unicode sparkline (`▁▂▃▄▅▆▇█`). Each call appends the latest value; old values scroll left off the edge.

```javascript
// Immediate
draw_plot(val, 80, "lfo");

// Scheduled — visualize a signal at every stride tick across a bar
let plot_width = 120;
let stride = 3840 / plot_width;
for (let i = 0; i < 3840; i++) {
  let sig = signal_from(my_phasor);
  if (i % stride == 0) {
    draw_plot(sig, plot_width, "phasor", at = i);
  }
}
```

### draw_array — Array Bar Chart

Draws a whole array of 0.0-1.0 values at once, one cell per element, e.g. the output of `spectrum()`. The first number is the height in rows: 1 (the default) gives a one-line sparkline with each cell coloured by its level; more rows give a level-meter style bar chart that's green at the bottom, yellow higher up and red at the top. An optional second number is the total width in columns, shared evenly between the values (by default each value is 2 columns wide). Values outside 0-1 are clamped and non-numbers count as 0.

```javascript
draw_array([0.1, 0.5, 0.9, 0.3]);                     // one line
draw_array(spectrum(dx, 16), 8, "dx", row=1);         // 8-row analyzer pinned at the top
draw_array(spectrum(dx, 16), 8, 64, "dx", row=1);     // same, 64 columns wide
draw_array(spectrum(sbdrum, 8), 4, "drums", row=10);  // a second one below it
```

A wider chart makes each value a wider block. For a smoother curve (e.g. a sine), give it more values instead:

```javascript
let wav = [];
for (let i = 0; i < 64; i++) {
  push(wav, (sin(TWO_PI * i / 64) + 1) / 2);
}
draw_array(wav, 8, 64, "sine");   // 64 values, 1 column each
```

It takes the same `row=` and `at=` as `draw_plot`. With `row=N` it takes up rows N to N+height-1, so leave that much space between stacked displays. Without `row=` it redraws in place at the cursor.

### draw_graph — Line Graph

Takes the same arguments as `draw_array`, `(arr, height, width, "label", at=, row=)`, but draws a line through the values instead of bars, so a sine looks like a sine. It's drawn with braille characters: each one holds a 2x4 grid of dots, so the line is 4 times finer than a text row and twice as fine as a column. Neighbouring points are joined, so steep parts stay connected.

```javascript
let wav = [];
for (let i = 0; i < 16; i++) {
  push(wav, (sin(TWO_PI * i / 16) + 1) / 2);
}
draw_graph(wav, 6, 32, "sine");
```
```
     [    ⢀⠤⠒⠊⠉⠉⠒⠢⣀                   ]
     [  ⡠⠔⠁        ⠑⢄                 ]
     [⡠⠊             ⠑⢄               ]
     [                 ⠑⢄             ]
     [                   ⠑⢄        ⢀⡠⠊]
sine [                     ⠉⠒⠤⢄⣀⡠⠤⠒⠁  ]
```

It needs a font with braille characters, which most terminal fonts on macOS have.

### freqview — Full-Screen Spectrum Analyser

`freqview()` takes over the terminal with a live spectrum of the whole mix (after FX and master volume). `freqview(dx)` shows just one sound generator. Press **Esc** or **q** to close it: the REPL comes back exactly as it was. It's meant for the studio, for a quick look at what the current sound is doing, not for live sets.

```javascript
freqview();      // whole mix
freqview(dx);    // just dx
freqview(false); // close it from code (e.g. from a comp)
```

The display is 80 columns wide and as tall as the terminal allows, on a log frequency scale from 30 Hz to 16 kHz, labelled along the bottom, with dB down the left. It redraws about 25 times a second. Bars fall back smoothly, and a white `▔` marks each column's recent peak, holding for about a second before falling. The footer shows the loudest frequency and its level.

A few things to know:

- The display is tilted by +3 dB per octave around 1 kHz (lows drawn lower, highs higher), so a typical mix, which naturally rolls off towards the top, reads roughly level. The dB scale and the "loudest" readout are measured at 1 kHz without the tilt.
- It analyses 2048 samples (about 46 ms), so each FFT bin is about 21 Hz wide. That's fine above 200 Hz, but a single bass note shows as a hump rather than a sharp line.
- While it's open it owns the keyboard. Anything your code prints in the meantime is held and shown once it closes; `draw_*` displays are skipped.
- Unlike `spectrum()`, which is per generator, `freqview()` with no argument can see the final mix.

### row= — Multi-Row Stacked Display

All the draw functions accept a `row=N` keyword argument that pins the output to terminal row N (1 is the top line). Pinned rows are kept out of the scrolling area, so normal output scrolls underneath them, and you can stack several visualizations without them overwriting each other. Ctrl-L clears the screen but keeps the pinned rows. `draw_plot` with both `at=` and `row=` switches to waveform mode: it draws one bar across the row (each value lands in the column for its position in the bar) and clears the row at the start of the next bar.

```javascript
// Three signals displayed simultaneously on separate rows
for (let i = 0; i < 3840; i++) {
  let sig1 = signal_from(ph1);
  let sig2 = signal_from(ph2);
  let sig3 = sub1(sig1, 4);    // sub1 = ramp_rate(), made in setup()
  if (i % stride == 0) {
    draw_plot(sig1, plot_width, "raw", at = i, row = 1);
    draw_plot(sig2, plot_width, "ph2", at = i, row = 2);
    draw_plot(sig3, plot_width, "x4 ", at = i, row = 3);
  }
}
```

### Full Example — Sub-Ramps, Triggers and Visualization

This is the pattern from `SBTraxx/phazor_example.sb`. A master bar-length ramp drives two dividers; a third divider is modulated by the second (FM-style ratio control). Triggers fire notes; `draw_plot` shows all four signals stacked on fixed rows.

```javascript
let phazor_draw = comp()
{
  setup()
  {
    let fullramp = phasor(32);         // master 1-bar ramp, 32 steps

    let sub1 = ramp_rate();
    let sub2 = ramp_rate();
    let sub3 = ramp_rate();

    let hit1 = wrap_trigger();
    let hit2 = wrap_trigger();
  }
  run()
  {
    for (let i = 0; i < 32; i++) {     // 120 ticks per step
      let r = signal_from(fullramp);

      let s1 = sub1(r, 8/3);             // ~2.67 cycles/bar; drifts
      let s2 = sub2(r, 5);               // 5 cycles/bar
      let s3 = sub3(s1, 1 + 4 * s2);     // s1 sped up 1x-5x by s2 (FM)

      if (hit1(s1)) { note_on_at(sg,  60, i * 120, vel=80, dur=120); }
      if (hit2(s2)) { note_on_at(sg2, 64, i * 120, vel=60, dur=80);  }

      draw_plot(r,  32, "r  ", at=i*120, row=1);
      draw_plot(s1, 32, "s1 ", at=i*120, row=2);
      draw_plot(s2, 32, "s2 ", at=i*120, row=3);
      draw_plot(s3, 32, "s3 ", at=i*120, row=4);
    }
  }
}
```

Key points:
- `phasor(32)` with a 32-step loop calculates 32 times a bar rather than on every one of the 3840 ticks. That's far lighter on the CPU and gives the same triggers. Each step is 120 ticks, hence `i * 120` for `at=` and `note_on_at`.
- Each ramp must move less than half a cycle per step for `wrap_trigger` to spot the wrap, so with 32 steps keep ramps under about 16 cycles per bar (`s3` here peaks at ~13). Use `phasor(64)` and a 64-step loop for faster ramps.
- Each `ramp_rate()` call is independent — they share the master ramp as input but each keeps its own phase.
- `wrap_trigger` fires when the sub-ramp wraps, not on the master ramp.
- `draw_plot` with `at=` and `row=N` pins each signal to a fixed terminal row, one column per step. `Ctrl-L` parks the cursor below all active rows automatically.

**Tips:**
- Leave at least `row=` + 1 blank lines at the bottom of your terminal before the prompt so the display doesn't overlap it
- Labels are included in the sparkline line so keep them the same length (pad with spaces) for alignment
- `draw_bar` is ideal for slow-changing values (volume, filter cutoff); `draw_plot` is better for signals that evolve over a bar

### Browser Visualizer — jsEQ over WebSocket

[jsEQ](https://github.com/sideb0ard/jsEQ) is a browser spectrum analyzer and oscilloscope for SoundB0ard's output. SoundB0ard's WebSocket server always runs on port 8080 while Sbsh is up; you only need to turn on the audio stream.

1. In Sbsh: `websock(true);` (the status bar changes to `ws:on`)
2. In the jsEQ directory: `python3 webserv.py` (serves on port 8000 with the headers jsEQ needs)
3. Open http://localhost:8000 and click **Start**; the dot next to it turns green when connected

| Command | What it does |
|---|---|
| `websock(true)` | Start streaming the master audio to connected clients |
| `websock(false)` | Stop streaming |
| `websock()` | Show whether streaming is on and how many clients are connected |

`spectrum()` results are sent to connected clients whether or not streaming is on, and show up in jsEQ's **spectrum() calls** panel (see [Watching spectrum() in jsEQ](#watching-spectrum-in-jseq)).

#### Controlling sound generators from jsEQ

Click **+ new soundgen viz** in jsEQ to open a tab, then pick one of Sbsh's running sound generators from the drop-down. You don't need `websock(true)` or **Start** for this: the tab uses its own connection, which doesn't receive the audio stream.

- **`cloud()`** gets a full panel:
  - a view of each sample, with its waveform, playhead (click or drag to move it), the LFO's range and every live grain (height = pitch, blue = reversed)
  - XY pads for grain length × rate (with a **sync** switch for tempo divisions), LFO depth × rate, pitch × spray and the note envelope
  - controls for the rest of its params, and a keyboard to play it
- **Every other generator** gets a panel with a control for each of its params, grouped into cards (envelopes are drawn as you change them), plus:
  - **`fmsynth()`:** a diagram of the current algorithm, showing which operators modulate which, with carriers lit by their output level and op4's feedback loop. Click one of the 8 small diagrams to switch algorithm. Each operator's card says whether it's a carrier or a modulator.
  - **`drumsynth()`:** a pad per voice (kick, snare, clap, hats, fm 1–3, lazer) to trigger it, and a tab per voice for its controls. Hitting a pad opens that voice's tab.
  - **`loop()`:** each buffer's waveform and playhead (click to move it), the one-shot actions (scramble, stutter, reverse, ...) as buttons, and the buffer xfader.
  - **`sample()`:** the waveform with its playhead and a **play** pad.
  - **`subsynth()`, `wavsynth()`, `fmsynth()`:** a keyboard.
- **Effects:** every panel, `cloud()` included, ends with the generator's effects (`fx0`, `fx1`, ...): an on/off switch and a control for each param. Effects added or cleared with `add_fx`/`clear_fx` appear and disappear as you go.

Sbsh describes each generator's and effect's params (name, range, kind) in a schema it sends to jsEQ, so a param added in Sbsh gets a control without changing jsEQ.

Changes go through the same path as `set` in Sbsh, and the panel follows changes made in Sbsh too. Open as many tabs as you like. jsEQ connects to port 8080; open `index.html?ws=PORT` to use another port.

Clients speak JSON over the websocket (see `src/websocket/ws_control.h`):

```json
{"type":"list"}
{"type":"state","id":3}
{"type":"set","id":3,"param":"pos","value":30,"buf":1}
{"type":"set","id":3,"param":"mx","value":0.5,"fx":0}
{"type":"set","id":3,"param":"active","value":0,"fx":1}
{"type":"note","id":3,"note":60,"vel":100,"on":true}
{"type":"schema"}
```

`"fx":N` targets the generator's `fxN`, like `set gen:fxN:param`; `"active"` turns an effect on or off. `{"type":"schema"}` gets back every generator's and effect's params. Sbsh answers it straight away, without involving the audio thread.

---

## 13. File-Based Workflow

Move beyond the REPL and write reusable scripts.

### Writing .sb Files

Create files with `.sb` extension in the `SBTraxx/` directory:

**my_beat.sb:**
```javascript
# This is a comment

let drums = drumsynth();
load_preset(drums, "TR808");

let kick_comp = comp()
{
  setup()
  {
    let kicks = [1, 0, 0, 0,  0, 0, 1, 0,  0, 0, 0, 0,  1, 0, 0, 0];
  }
  run()
  {
    for (let i = 0; i < 16; i++) {
      if (kicks[i] == 1) {
        note_on_at(drums, 0, i * pp, vel = 100);
      }
    }
  }
}
```

Then from the command shell, start monitoring the file:

```javascript
SB#> monitor("SBTraxx/my_beat.sb");
```

This imports all the contents, so your variables, Computations and functions are availble. You can then either run it once with it's name.

```javascript
SB#> kick_comp();
```

or you can assign it to one of the Process slots with:
```javascript
p1 # kick_comp;
```

This will evaluate the run() function at the start of every bar.
Now that you're monitoring the file, you can edit and resave the file, and it will automatically be reloaded.


### Project Organization

```
SoundB0ard/
├── SBTraxx/              # Your tracks and patterns
│   ├── my_beat.sb
│   └── bass_lines.sb
├── settings/             # Presets
│   ├── drumpresets.dat
│   └── BEAT_STYLE_DRUM_KITS.txt
└── wavs/                 # Sample library
    ├── bd/
    ├── sd/
    └── vox/
```

### Startup Script

Edit `startup.sb` in the root directory - it runs automatically on launch:

```javascript
// startup.sb - auto-loads on startup
print("Welcome to my SoundB0ard setup!");
bpm(120);

// Load your default instruments
let drums = drumsynth();
load_preset(drums, "TR808");
```

---

## 14. Reference

### Quick Command Cheat Sheet

```javascript
// Sound Generators
drumsynth()                  // Drum machine
dxsynth()              // FM synth
subsynth()            // Subtractive synth
loop("path")           // Granular looper
sample("path")           // Load audio sample

// Playback
note_on(inst, note, vel, dur)
note_on_at(inst, note, time, vel, dur)

// Parameters
set inst:param value
set inst:fx0:param value
info(inst)

// Presets
load_preset(inst, "NAME")
save_preset(inst, "NAME")
list_presets(inst)

// Mixing
vol inst value
pan inst value
send("delay", inst, level)    // Route generator to mixer delay (default 0.4)
send("reverb", inst, level)   // Route generator to mixer reverb
send("distort", inst, level)  // Route generator to mixer slot 2 (DJ EQ)
set_send(inst, fx, level)     // Update send level after routing
global_reverb(amt)            // Global reverb send (0.0-1.0)
global_delay(amt)             // Global delay send (0.0-1.0)
global_distort(amt)           // Global distortion send (0.0-1.0)
global_reverb_fb(amt)         // Global reverb feedback (0.0-0.98)
global_delay_fb(amt)          // Global delay feedback (0.0-0.98)
global_distort_fb(amt)        // Global distortion feedback (0.0-0.98)

// MIDI
midi_init()            // Open MIDI device
midi_assign(inst)      // Route MIDI notes to instrument
midi_bars(n)           // Set recording length in bars (default 2)
midi_rec()             // Toggle recording (auto-enables loop)
midi_quantize(16)      // Snap recording to 16th-note grid
midi_dump()            // Get recording as MidiArray
midi2array(m)          // Convert to [notes_arrays, durs_arrays]

// Timing
bpm(tempo)
pp                     // Pulses per 16th note

// Patterns
comp() { setup() {} run() {} }
p31 # comp_name
count                  // Current bar number

```

### Common Patterns

**Basic Four-on-Floor:**
```javascript
let kicks = [1, 0, 0, 0,  1, 0, 0, 0,  1, 0, 0, 0,  1, 0, 0, 0];
```

**2 and 4 Snare:**
```javascript
let snares = [0, 0, 0, 0,  1, 0, 0, 0,  0, 0, 0, 0,  1, 0, 0, 0];
```

**Eighth-Note Hats:**
```javascript
let hats = [1, 0, 1, 0,  1, 0, 1, 0,  1, 0, 1, 0,  1, 0, 1, 0];
```

**Euclidean Rhythm (5 hits in 16 steps):**
```javascript
let pattern = bjork(5, 16);
```

### Keyboard Shortcuts

```
Ctrl+D    - Exit SoundB0ard
↑/↓       - Command history

// MIDI record mode (enter with midi_rec()):
SPACE     - Toggle recording on/off (prompt shows ⏺ REC> when active)
` or ESC  - Exit record/loop mode, return to normal prompt
```

### Sample Library Organization

```
wavs/
├── bd/       - Bass drums (kick8.aif, wuk77.aiff, etc.)
├── sd/       - Snares (2snare.aif, etc.)
├── cp/       - Claps (clap17.aif, kNackr.aiff, etc.)
├── ch/       - Closed hi-hats (2hat.aif, etc.)
├── oh/       - Open hi-hats
├── perc/     - Percussion (uus.wav, chezShaker.aiff, etc.)
├── vox/      - Vocals and voice samples
└── noises/   - Sound effects (powerup.wav, etc.)
```

### Function Categories

Type `help <command>` for any built-in function's usage, arguments and an example (e.g. `help sched`), and `help commands` to list them all by category. `help` on its own lists the broader topics.

Functions by category:

- **Arrays**: len, append, bjork
- **Math**: min, max, abs, pow, sqrt
- **Random**: rand, rincr
- **Control**: incr, dincr
- **Timing**: note_on, note_on_at, bpm
- **Sound**: drum, sample, dxsynth, subsynth
- **Effects**: set, getparam
- **File I/O**: run, track, save_preset, load_preset
- **Debug**: print, info

---

## Where to Go Next

- If you got this far, wow! Hit me up!

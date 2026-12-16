#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "filebuffer.h"
#include "granular_engine.h"
#include "soundgenerator.h"

namespace SBAudio {

// GrainCloud — a playable granular instrument (inspired by Delta-V
// SpaceCraft), as opposed to GranularLooper's bar-locked loop playback.
//
// A playhead sits at a position in the sample (optionally drifting with
// `scan` and modulated by a tempo-synced position LFO). Grains fire from
// there either at a free rate or on a tempo grid, and each new grain takes
// the next pitch from the held notes. Dense, overlapping grains turn held
// notes into a chord; sparse, short grains turn them into an arpeggio.
//
// Up to two samples (like SpaceCraft's two engines): add_buf() loads the
// second, `xfade` blends them, and each has its own playhead and tuning.
class GrainCloud : public SoundGenerator {
 public:
  static constexpr int kMaxNotes = 16;
  static constexpr int kMaxGrains = 128;
  static constexpr int kMaxSources = 2;

  explicit GrainCloud(std::string filename);
  // For tests: use an already-loaded buffer.
  explicit GrainCloud(std::unique_ptr<FileBuffer> fb);
  ~GrainCloud() override = default;

  StereoVal GenNext(mixer_timing_info tinfo) override;
  std::string Info() override;
  std::string Status() override;
  void SetParam(std::string name, double val) override;
  // set c:buf[N]:param — per-sample pos, scan, tune, gain, distortion.
  void SetSubParam(int id, std::string name, double val) override;
  // add_buf(c, file) — loads the second sample; ignored once both are full.
  void AddBuffer(std::unique_ptr<FileBuffer> fb) override;
  // Params, playheads, notes and live grain positions for jsEQ's cloud tab.
  void CaptureUi(UiState& out, bool include_waveform) override;

  void Start() override;
  void Stop() override;
  void NoteOn(midi_event ev) override;
  void NoteOff(midi_event ev) override;
  void AllNotesOff() override;

  // Read-only state, for Info() and tests.
  int NumSoundingNotes() const;
  int64_t grains_launched() const {
    return grains_launched_;
  }
  int64_t grains_skipped() const {
    return grains_skipped_;
  }
  double last_pitch_ratio() const {
    return last_pitch_ratio_;
  }
  int last_read_idx() const {
    return last_read_idx_;
  }
  int last_source() const {
    return last_source_;
  }
  int num_sources() const {
    return num_sources_;
  }
  const GranularEngine& engine() const {
    return engine_;
  }

 private:
  struct Note {
    bool used{false};
    bool key_down{false};  // false once NoteOff arrives (even if held)
    int midi{0};
    double velocity{1.0};  // 0–1
    int64_t on_sample{0};
    int64_t off_sample{-1};    // -1 while sounding (not yet released)
    double level_at_off{0.0};  // note-envelope level when release started
    uint32_t order{0};         // insertion order, for "as played" arps
  };

  // One loaded sample with its own playhead and tuning.
  static constexpr double kDefaultRoot = 60.0;  // C4, without a detected pitch
  struct Source {
    std::unique_ptr<FileBuffer> fb;
    double pos{0.0};   // playhead, 0–1 of the sample
    double scan{0.0};  // playhead drift: 1 = real-time, <0 backwards
    double playhead_frames{0.0};
    double tune{0.0};  // semitones; fractions for fine tuning
    // The MIDI note this sample sounds at: a played note shifts it by
    // (note - root). Fractional, so a detected root also corrects cents.
    double root{kDefaultRoot};
  };
  // Sets src.root to its detected pitch, or kDefaultRoot without one.
  static void UseDetectedRoot(Source& src);
  // The pitch guess made when the sample was loaded, or null. Read straight
  // from the FileBuffer: copying it would allocate (it holds a vector), and
  // AddBuffer runs on the audio thread.
  static const PitchGuess* Guess(const Source& src);
  void InitSource(Source& src, std::unique_ptr<FileBuffer> fb);
  static std::string RootString(const Source& src);

  void Init();
  static int Frames(const Source& src);
  bool SetSourceParam(Source& src, const std::string& name, double val);
  // note < 0: the drone, at each sample's own pitch.
  void LaunchFromSource(int idx, double note, double gain, int64_t now);
  void FireGrain(int64_t now);
  double NoteLevel(const Note& n, int64_t now) const;
  void ReleaseNote(Note& n, int64_t now);
  void ReleaseUnheldNotes();
  void ReapFinishedNotes(int64_t now);
  double LfoValue() const;  // -1..1

  std::array<Source, kMaxSources> sources_{};
  int num_sources_{0};
  GranularEngine engine_{kMaxGrains};

  std::array<Note, kMaxNotes> notes_{};
  uint32_t note_counter_{0};
  uint32_t arp_step_{0};

  // ── parameters ──────────────────────────────────────────────────────────
  double rate_{20.0};       // grains per second (free mode)
  int sync_{0};             // grains per bar on the tempo grid; 0 = free
  double grain_ms_{100.0};  // grain length
  double spray_ms_{0.0};
  double pitch_{1.0};  // global ratio; negative plays grains backwards
  int arp_{0};         // 0 as played, 1 up, 2 down, 3 random
  bool hold_{false};   // latch notes after NoteOff
  bool drone_{false};  // with no notes, play each sample at its own pitch
  double attack_ms_{10.0};
  double release_ms_{300.0};
  double lfo_depth_{0.0};  // max offset from playhead, % of sample
  double lfo_rate_{1.0};   // cycles per bar
  int lfo_shape_{0};       // 0 sine, 1 triangle, 2 saw
  double xfade_{0.5};      // 0 = sample 0 only, 1 = sample 1 only
  int xmode_{0};           // 0 mix (grain from each), 1 scatter (pick one)

  // ── runtime state ───────────────────────────────────────────────────────
  double lfo_phase_{0.0};  // 0–1
  double next_fire_sample_{0.0};
  bool fire_now_{true};
  int64_t last_cur_sample_{0};
  float bpm_{120.0f};

  double out_gain_{1.0};
  double out_gain_target_{1.0};

  int64_t grains_launched_{0};
  int64_t grains_skipped_{0};
  double last_pitch_ratio_{1.0};
  int last_read_idx_{0};
  int last_source_{0};
};

}  // namespace SBAudio

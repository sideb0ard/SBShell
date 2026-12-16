#pragma once

#include <vector>

namespace SBAudio {

// A rough guess at a sample's fundamental pitch.
struct PitchGuess {
  // kPitch: a clear periodic pitch (single notes, most basses and leads).
  // kChord: no single pitch; the root of the best-matching major or minor
  // triad in the spectrum (chords, pads), a looser guess.
  enum class Method { kNone, kPitch, kChord };
  Method method{Method::kNone};
  bool found{false};
  double hz{0.0};
  double midi{0.0};        // fractional MIDI note (69 = A440)
  double confidence{0.0};  // 0–1: how clear the pitch is, and how steady
  int windows_voiced{0};   // windows with a clear pitch
  int windows_heard{0};    // windows loud enough to judge
  std::vector<double> window_midis;  // each voiced window's pitch, in order
};

// Estimates the pitch of an interleaved buffer. If no single pitch emerges, it
// falls back to the root of the chord the spectrum matches best (kChord).
//
// The single-pitch pass: Uses the FFT to compute a
// normalised autocorrelation (as in McLeod's pitch method) over up to
// up to 24 windows spread through the sample, skipping quiet ones. Windows
// vote, weighted by how clear their pitch is: first on the note (pitch class),
// since windows often disagree by an octave, then on the octave. Too slow for
// the audio thread: call it when a sample is loaded.
//
// found is false for noise, percussion and silence, or when the windows
// disagree too much to give an answer.
PitchGuess DetectPitch(const std::vector<double>& interleaved, int channels,
                       int sample_rate, double min_hz = 40.0,
                       double max_hz = 2000.0);

}  // namespace SBAudio

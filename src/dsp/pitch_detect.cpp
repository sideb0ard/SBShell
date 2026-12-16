#include "dsp/pitch_detect.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <map>

#include "dsp/sbfft.h"

namespace SBAudio {

namespace {

constexpr int kWindow = 2048;  // 46 ms at 44.1 kHz: lags up to 1024 (~43 Hz)
constexpr int kMaxWindows = 24;
// A window's pitch takes part in the vote if its autocorrelation peak is at
// least this clear; clearer windows count for more.
constexpr double kMinClarity = 0.5;
// Below this overall confidence, report no pitch at all.
constexpr double kMinConfidence = 0.2;
// Take the first peak at least this fraction of the highest one: the highest
// is often a multiple of the period, which would read an octave (or more) low.
constexpr double kPeakThreshold = 0.9;

struct WindowPitch {
  double hz;
  double clarity;
};

// Normalised square difference function of one window, via FFT
// autocorrelation, then McLeod-style peak picking. Returns hz = 0 if no peak.
WindowPitch AnalyseWindow(const std::vector<double>& x, int sample_rate,
                          int min_lag, int max_lag) {
  const int w = static_cast<int>(x.size());
  // Zero-pad to 2w so the circular correlation equals the linear one.
  int n = 1;
  while (n < 2 * w) n <<= 1;
  std::vector<std::complex<double>> spec(n);
  for (int i = 0; i < w; i++) spec[i] = x[i];
  FFT(spec);
  for (auto& v : spec) v = std::norm(v);  // power spectrum
  iFFT(spec);                             // -> autocorrelation r[tau]

  // m[tau] = sum over the overlap of x[j]^2 + x[j+tau]^2, updated per lag.
  double m = 0.0;
  for (int i = 0; i < w; i++) m += 2.0 * x[i] * x[i];
  std::vector<double> nsdf(max_lag + 2, 0.0);
  for (int tau = 0; tau <= max_lag + 1 && tau < w; tau++) {
    if (tau > 0) m -= x[tau - 1] * x[tau - 1] + x[w - tau] * x[w - tau];
    nsdf[tau] = m > 1e-12 ? 2.0 * spec[tau].real() / m : 0.0;
  }

  // Skip the lobe around lag 0: start after the first dip below zero.
  int tau = 1;
  while (tau <= max_lag && nsdf[tau] > 0.0) tau++;

  // Highest point of each positive lobe ("key maxima").
  std::vector<int> peaks;
  while (tau <= max_lag) {
    while (tau <= max_lag && nsdf[tau] <= 0.0) tau++;
    int best = -1;
    while (tau <= max_lag && nsdf[tau] > 0.0) {
      if (tau >= min_lag && (best < 0 || nsdf[tau] > nsdf[best])) best = tau;
      tau++;
    }
    if (best > 0) peaks.push_back(best);
  }
  if (peaks.empty()) return {0.0, 0.0};

  double highest = 0.0;
  for (int p : peaks) highest = std::max(highest, nsdf[p]);
  int pick = peaks.front();
  for (int p : peaks) {
    if (nsdf[p] >= kPeakThreshold * highest) {
      pick = p;
      break;
    }
  }

  // Parabolic interpolation for a lag between samples.
  double lag = pick;
  double clarity = nsdf[pick];
  if (pick > 0 && pick + 1 < static_cast<int>(nsdf.size())) {
    const double a = nsdf[pick - 1], b = nsdf[pick], c = nsdf[pick + 1];
    const double denom = a - 2.0 * b + c;
    if (std::abs(denom) > 1e-12) {
      const double shift = 0.5 * (a - c) / denom;
      if (std::abs(shift) < 1.0) {
        lag += shift;
        clarity = b - 0.25 * (a - c) * shift;
      }
    }
  }
  return {static_cast<double>(sample_rate) / lag, std::min(1.0, clarity)};
}

}  // namespace

namespace {

PitchGuess DetectPeriodicPitch(const std::vector<double>& interleaved,
                               int channels, int sample_rate, double min_hz,
                               double max_hz) {
  PitchGuess guess;
  channels = std::max(1, channels);
  const int frames = static_cast<int>(interleaved.size()) / channels;
  if (frames < kWindow || sample_rate <= 0) return guess;

  const int min_lag =
      std::max(2, static_cast<int>(std::floor(sample_rate / max_hz)));
  const int max_lag =
      std::min(kWindow / 2, static_cast<int>(std::ceil(sample_rate / min_hz)));

  // Mono windows spread evenly through the sample.
  const int num_windows = std::min(kMaxWindows, frames / kWindow);
  const int span = frames - kWindow;
  std::vector<std::vector<double>> windows;
  std::vector<double> rms;
  for (int i = 0; i < num_windows; i++) {
    const int start = num_windows > 1 ? span * i / (num_windows - 1) : 0;
    std::vector<double> x(kWindow);
    double mean = 0.0;
    for (int j = 0; j < kWindow; j++) {
      double s = 0.0;
      for (int c = 0; c < channels; c++)
        s += interleaved[static_cast<size_t>(start + j) * channels + c];
      x[j] = s / channels;
      mean += x[j];
    }
    mean /= kWindow;
    double sq = 0.0;
    for (double& s : x) {
      s -= mean;
      sq += s * s;
    }
    windows.push_back(std::move(x));
    rms.push_back(std::sqrt(sq / kWindow));
  }

  // Only judge windows within 20 dB of the loudest: tails and gaps are
  // mostly noise and would drag the answer around.
  const double loudest = *std::max_element(rms.begin(), rms.end());
  if (loudest < 1e-4) return guess;

  std::vector<double> midis, clarities;
  for (size_t i = 0; i < windows.size(); i++) {
    if (rms[i] < loudest * 0.1) continue;
    guess.windows_heard++;
    WindowPitch wp = AnalyseWindow(windows[i], sample_rate, min_lag, max_lag);
    if (wp.hz <= 0.0 || wp.clarity < kMinClarity) continue;
    if (wp.hz < min_hz || wp.hz > max_hz) continue;
    midis.push_back(69.0 + 12.0 * std::log2(wp.hz / 440.0));
    clarities.push_back(wp.clarity);
  }
  guess.windows_voiced = static_cast<int>(midis.size());
  guess.window_midis = midis;
  if (guess.windows_heard == 0) return guess;

  // Vote on pitch class first: windows often land an octave (or a fifth)
  // away from each other while agreeing on the note. Each window votes with
  // its clarity for the classes within half a semitone of its own.
  auto pc_dist = [](double a, double b) {
    double d = std::fmod(std::abs(a - b), 12.0);
    return std::min(d, 12.0 - d);
  };
  const size_t n = midis.size();
  if (n == 0) return guess;
  double best_weight = 0.0;
  size_t best = 0;
  for (size_t i = 0; i < n; i++) {
    double w = 0.0;
    for (size_t j = 0; j < n; j++)
      if (pc_dist(midis[i], midis[j]) <= 0.5) w += clarities[j];
    if (w > best_weight) {
      best_weight = w;
      best = i;
    }
  }
  // Among the windows on that note, vote on the octave; ties go low.
  std::map<int, double> octave_weight;
  for (size_t j = 0; j < n; j++) {
    if (pc_dist(midis[best], midis[j]) > 0.5) continue;
    const double rel = midis[j] - midis[best];
    octave_weight[static_cast<int>(std::lround(rel / 12.0))] += clarities[j];
  }
  int octave = 0;
  double octave_best = -1.0;
  for (const auto& [o, w] : octave_weight) {
    if (w > octave_best + 1e-9) {
      octave_best = w;
      octave = o;
    }
  }
  // The pitch: clarity-weighted mean of the agreeing windows, each moved into
  // the chosen octave (keeps the cents).
  double sum = 0.0, weight = 0.0;
  for (size_t j = 0; j < n; j++) {
    if (pc_dist(midis[best], midis[j]) > 0.5) continue;
    const double rel = midis[j] - midis[best];
    const double shifted = midis[j] - 12.0 * std::lround(rel / 12.0);
    sum += clarities[j] * (shifted + 12.0 * octave);
    weight += clarities[j];
  }
  guess.midi = sum / weight;
  guess.hz = 440.0 * std::pow(2.0, (guess.midi - 69.0) / 12.0);

  // Confidence: the agreeing windows' clarity, over every window loud enough
  // to judge. A note heard clearly all the way through scores near 1.
  guess.confidence = std::min(1.0, best_weight / guess.windows_heard);
  double voiced_weight = 0.0;
  for (double c : clarities) voiced_weight += c;
  const int agreeing =
      static_cast<int>(std::count_if(midis.begin(), midis.end(), [&](double m) {
        return pc_dist(midis[best], m) <= 0.5;
      }));
  // Enough of the sample has to agree for this to mean anything.
  guess.found = agreeing >= std::min(2, guess.windows_heard) &&
                best_weight >= 0.4 * voiced_weight &&
                guess.confidence >= kMinConfidence;
  if (guess.found) guess.method = PitchGuess::Method::kPitch;
  return guess;
}

constexpr int kChromaWindow = 8192;  // 186 ms: 5.4 Hz bins
constexpr int kMaxChromaWindows = 12;
constexpr double kChromaMinHz = 60.0;
constexpr double kChromaMaxHz = 5000.0;
// A chord guess is looser than a clear pitch, so it never scores above this.
constexpr double kChromaMaxConfidence = 0.6;

double HzToMidi(double hz) {
  return 69.0 + 12.0 * std::log2(hz / 440.0);
}

// Chroma fallback for chords and pads: sums spectral peaks into 12 pitch
// classes, then picks the major or minor triad that holds the most of that
// energy. The octave comes from the lowest strong peak on the root.
PitchGuess DetectChordRoot(const std::vector<double>& interleaved, int channels,
                           int sample_rate) {
  PitchGuess guess;
  const int frames = static_cast<int>(interleaved.size()) / channels;
  if (frames < kWindow) return guess;
  const int win = std::min(kChromaWindow, frames);
  const int num_windows =
      std::max(1, std::min(kMaxChromaWindows, frames / win));
  const int span = frames - win;

  // Hann-windowed mono slices, skipping quiet ones as the pitch pass does.
  std::vector<std::vector<double>> windows;
  std::vector<double> rms;
  for (int i = 0; i < num_windows; i++) {
    const int start = num_windows > 1 ? span * i / (num_windows - 1) : 0;
    std::vector<double> x(win);
    double sq = 0.0;
    for (int j = 0; j < win; j++) {
      double s = 0.0;
      for (int c = 0; c < channels; c++)
        s += interleaved[static_cast<size_t>(start + j) * channels + c];
      s /= channels;
      sq += s * s;
      x[j] = s * (0.5 - 0.5 * std::cos(2.0 * M_PI * j / (win - 1)));
    }
    windows.push_back(std::move(x));
    rms.push_back(std::sqrt(sq / win));
  }
  const double loudest = *std::max_element(rms.begin(), rms.end());
  if (loudest < 1e-4) return guess;

  const int n = kChromaWindow;
  const double hz_per_bin = static_cast<double>(sample_rate) / n;
  const int lo_bin = static_cast<int>(std::ceil(kChromaMinHz / hz_per_bin));
  const int hi_bin =
      std::min(n / 2 - 1, static_cast<int>(kChromaMaxHz / hz_per_bin));
  std::array<double, 12> chroma{};
  // Per window: the strong peaks, to find the root's octave afterwards.
  std::vector<std::vector<std::pair<double, double>>> window_peaks;
  for (size_t w = 0; w < windows.size(); w++) {
    if (rms[w] < loudest * 0.1) continue;
    guess.windows_heard++;
    std::vector<std::complex<double>> spec(n);
    for (int j = 0; j < win; j++) spec[j] = windows[w][j];
    FFT(spec);
    std::vector<double> mag(n / 2);
    for (int k = 0; k < n / 2; k++) mag[k] = std::abs(spec[k]);
    double max_mag = 0.0;
    for (int k = lo_bin; k <= hi_bin; k++) max_mag = std::max(max_mag, mag[k]);
    if (max_mag <= 0.0) continue;
    std::vector<std::pair<double, double>> peaks;  // (midi, relative level)
    for (int k = lo_bin; k <= hi_bin; k++) {
      if (mag[k] < max_mag * 0.05) continue;  // ignore the noise floor
      if (mag[k] <= mag[k - 1] || mag[k] < mag[k + 1]) continue;
      // Parabolic interpolation of the peak's frequency.
      const double a = mag[k - 1], b = mag[k], c = mag[k + 1];
      const double denom = a - 2.0 * b + c;
      const double shift = std::abs(denom) > 1e-12 ? 0.5 * (a - c) / denom : 0;
      const double midi = HzToMidi((k + shift) * hz_per_bin);
      const int pc = ((static_cast<int>(std::lround(midi)) % 12) + 12) % 12;
      chroma[pc] += b / max_mag;
      peaks.push_back({midi, b / max_mag});
    }
    window_peaks.push_back(std::move(peaks));
  }
  double total = 0.0;
  for (double v : chroma) total += v;
  if (total <= 0.0) return guess;

  // Best triad: root + third + fifth, root weighted a little higher so a
  // lone note (whose harmonics give its fifth) names itself, not its fifth.
  double best_score = -1.0;
  int root = 0;
  for (int r = 0; r < 12; r++) {
    for (int third : {3, 4}) {
      const double score =
          1.2 * chroma[r] + chroma[(r + third) % 12] + chroma[(r + 7) % 12];
      if (score > best_score) {
        best_score = score;
        root = r;
      }
    }
  }
  const double in_triad =
      std::max(
          {chroma[root] + chroma[(root + 3) % 12] + chroma[(root + 7) % 12],
           chroma[root] + chroma[(root + 4) % 12] + chroma[(root + 7) % 12]}) /
      total;

  // Octave: the lowest peak on the root note at least a quarter as loud as
  // the window's loudest, taken per window, then the median.
  std::vector<double> octave_midis;
  for (const auto& peaks : window_peaks) {
    for (const auto& [midi, level] : peaks) {
      const double d = std::fmod(std::abs(midi - root), 12.0);
      if (std::min(d, 12.0 - d) <= 0.5 && level >= 0.25) {
        octave_midis.push_back(midi);
        break;  // peaks are in rising order: this is the lowest
      }
    }
  }
  double midi = 48.0 + root;  // no strong root peak: assume octave 3
  if (!octave_midis.empty()) {
    std::sort(octave_midis.begin(), octave_midis.end());
    midi = octave_midis[octave_midis.size() / 2];
    // Snap to the root's pitch class but keep the octave.
    midi = root + 12.0 * std::round((midi - root) / 12.0);
  }

  // In noise about a quarter of the energy lands on any three notes; a clean
  // triad puts nearly all of it there.
  guess.confidence =
      kChromaMaxConfidence * std::clamp((in_triad - 0.45) / 0.45, 0.0, 1.0);
  guess.found = guess.confidence >= kMinConfidence;
  if (!guess.found) return guess;
  guess.method = PitchGuess::Method::kChord;
  guess.midi = midi;
  guess.hz = 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
  return guess;
}

}  // namespace

PitchGuess DetectPitch(const std::vector<double>& interleaved, int channels,
                       int sample_rate, double min_hz, double max_hz) {
  channels = std::max(1, channels);
  if (sample_rate <= 0) return {};
  PitchGuess periodic =
      DetectPeriodicPitch(interleaved, channels, sample_rate, min_hz, max_hz);
  if (periodic.found) return periodic;
  PitchGuess chord = DetectChordRoot(interleaved, channels, sample_rate);
  // Keep the pitch pass's window details for anyone debugging either way.
  chord.windows_voiced = periodic.windows_voiced;
  chord.window_midis = periodic.window_midis;
  if (!chord.found) chord.windows_heard = periodic.windows_heard;
  return chord;
}

}  // namespace SBAudio

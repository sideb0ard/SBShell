// cppcheck-suppress-file syntaxError
#include "fx/resonator.h"

#include <gtest/gtest.h>

#include <cmath>
#include <random>
#include <vector>

namespace {

double NoteToFreq(double note) {
  return 440.0 * pow(2.0, (note - 69.0) / 12.0);
}

// Feeds a single click into a fully wet resonator and returns n samples of
// the left output.
std::vector<double> ImpulseResponse(Resonator &res, int n) {
  std::vector<double> out(n);
  for (int i = 0; i < n; i++) {
    double in = i == 0 ? 1.0 : 0.0;
    out[i] = res.Process({in, in}).left;
  }
  return out;
}

// Period of a ringing signal, in samples: the autocorrelation peak near
// the expected period, refined with parabolic interpolation. Every lag
// sums over the same number of samples, so a decaying signal doesn't pull
// the peak short.
double MeasurePeriod(const std::vector<double> &sig, double expected) {
  int max_lag = expected * 1.1 + 2;
  int window = sig.size() - max_lag;
  auto corr = [&](int lag) {
    double sum = 0;
    for (int i = 0; i < window; i++) sum += sig[i] * sig[i + lag];
    return sum;
  };
  int best = 0;
  double best_val = -1e300;
  for (int lag = expected * 0.9; lag <= expected * 1.1; lag++) {
    double v = corr(lag);
    if (v > best_val) {
      best_val = v;
      best = lag;
    }
  }
  double a = corr(best - 1), b = corr(best), c = corr(best + 1);
  return best + 0.5 * (a - c) / (a - 2 * b + c);
}

double CentsOff(double note, double period) {
  double expected = SAMPLE_RATE / NoteToFreq(note);
  return 1200.0 * log2(expected / period);
}

TEST(ResonatorTest, RingsInTune) {
  for (double note : {33.0, 45.0, 57.0, 69.0, 81.0}) {
    for (double damp : {0.0, 0.5, 1.0}) {
      Resonator res;
      res.SetParam("mx", 1.0);
      res.SetParam("decay", 3.0);
      res.SetParam("damp", damp);
      res.SetParam("note", note);
      auto out = ImpulseResponse(res, SAMPLE_RATE / 2);
      out.erase(out.begin(), out.begin() + SAMPLE_RATE / 10);  // past glide
      double period = MeasurePeriod(out, SAMPLE_RATE / NoteToFreq(note));
      EXPECT_LT(std::fabs(CentsOff(note, period)), 5.0)
          << "note " << note << " damp " << damp;
    }
  }
}

TEST(ResonatorTest, DecayTimeMatches) {
  // With no damping every harmonic decays at the comb's rate, so the
  // level after `decay` seconds should be ~60dB down.
  Resonator res;
  res.SetParam("mx", 1.0);
  res.SetParam("damp", 0.0);
  res.SetParam("decay", 0.5);
  res.SetParam("note", 45);
  auto out = ImpulseResponse(res, SAMPLE_RATE);

  auto rms = [&](double start_secs) {
    int start = start_secs * SAMPLE_RATE, len = SAMPLE_RATE / 20;
    double sum = 0;
    for (int i = start; i < start + len; i++) sum += out[i] * out[i];
    return sqrt(sum / len);
  };
  double drop_db = 20.0 * log10(rms(0.4) / rms(0.1));
  EXPECT_NEAR(drop_db, -36.0, 4.0);  // 0.3s of a 0.5s decay = 0.6 * -60dB
}

TEST(ResonatorTest, NoiseComesOutAtAboutTheSameLevel) {
  std::mt19937 rng(1);
  std::uniform_real_distribution<double> dist(-0.5, 0.5);
  for (double decay : {0.1, 1.0, 10.0}) {
    Resonator res;
    res.SetParam("mx", 1.0);
    res.SetParam("decay", decay);
    double in_sum = 0, out_sum = 0;
    for (int i = 0; i < SAMPLE_RATE * 2; i++) {
      double in = dist(rng);
      double out = res.Process({in, in}).left;
      if (i > SAMPLE_RATE) {  // skip the build-up
        in_sum += in * in;
        out_sum += out * out;
      }
    }
    double gain_db = 10.0 * log10(out_sum / in_sum);
    EXPECT_NEAR(gain_db, 0.0, 6.0) << "decay " << decay;
  }
}

TEST(ResonatorTest, NoteChangeDoesNotClick) {
  // Let the comb ring on its own (dark, so close to a sine), then hop notes
  // with the shortest glide. The read position slides rather than jumps,
  // so the output stays a smooth wave - its biggest step is about what a
  // sine at that pitch makes. A hard jump would step by up to 2x the peak.
  Resonator res;
  res.SetParam("mx", 1.0);
  res.SetParam("decay", 3.0);
  res.SetParam("damp", 1.0);
  res.SetParam("glide", 0);
  res.SetParam("note", 57);
  ImpulseResponse(res, SAMPLE_RATE / 5);

  double last = res.Process({0, 0}).left;
  for (double note : {64.0, 52.0, 69.0, 57.0}) {
    res.SetParam("note", note);
    double max_step = 0, peak = 0;
    for (int i = 0; i < SAMPLE_RATE / 30; i++) {
      double out = res.Process({0, 0}).left;
      max_step = std::max(max_step, std::fabs(out - last));
      peak = std::max(peak, std::fabs(out));
      last = out;
    }
    // A sine at 440Hz (the highest note here) steps by peak * 2*pi*f/SR;
    // allow 4x for the glide's pitch bend and leftover harmonics.
    double smooth_step = peak * 2.0 * M_PI * NoteToFreq(69) / SAMPLE_RATE;
    EXPECT_LT(max_step, smooth_step * 4) << "note -> " << note;
  }
}

}  // namespace

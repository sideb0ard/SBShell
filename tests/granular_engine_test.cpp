// cppcheck-suppress-file syntaxError
#include "granular_engine.h"

#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "defjams.h"

namespace {

using SBAudio::GranularEngine;

// Interleaved stereo test buffer: left = 220 Hz sine, right = 330 Hz sine.
std::vector<double> MakeStereoBuffer(int frames) {
  std::vector<double> buf(frames * 2);
  for (int i = 0; i < frames; i++) {
    buf[i * 2] = std::sin(2.0 * M_PI * 220.0 * i / SAMPLE_RATE);
    buf[i * 2 + 1] = 0.5 * std::sin(2.0 * M_PI * 330.0 * i / SAMPLE_RATE);
  }
  return buf;
}

struct Fingerprint {
  double sum_l{0}, sum_r{0}, energy{0};
};

// Drive the engine the way GranularLooper does: launch whenever the engine
// says so, reading forward through the buffer in real time.
Fingerprint RunEngine(GranularEngine& eng, std::vector<double>& buf,
                      int samples) {
  Fingerprint fp;
  const int frames = buf.size() / 2;
  for (int i = 1; i <= samples; i++) {
    if (eng.ShouldLaunch(i)) {
      int read_idx = (i % frames) * 2;
      eng.LaunchGrain(read_idx, &buf, 2, 1.0, i);
    }
    StereoVal v = eng.SumGrains();
    fp.sum_l += v.left;
    fp.sum_r += v.right;
    fp.energy += v.left * v.left + v.right * v.right;
  }
  return fp;
}

// Golden values recorded from the engine before the pool / attack-skew
// changes, so the default behaviour used by GranularLooper and Granulate is
// proven unchanged.
TEST(GranularEngineTest, DefaultTukeyOutputUnchanged) {
  auto buf = MakeStereoBuffer(SAMPLE_RATE);
  GranularEngine eng;
  eng.SetDensity(20);
  eng.SetOverlap(0.3);
  auto fp = RunEngine(eng, buf, 30000);
  EXPECT_NEAR(fp.sum_l, 16.439669642499, 1e-9);
  EXPECT_NEAR(fp.sum_r, 10.518831656113, 1e-9);
  EXPECT_NEAR(fp.energy, 18496.817244072405, 1e-7);
}

TEST(GranularEngineTest, DefaultHannOutputUnchanged) {
  auto buf = MakeStereoBuffer(SAMPLE_RATE);
  GranularEngine eng;
  eng.SetDensity(35);
  eng.SetOverlap(0.5);
  eng.SetEnvShape(1);
  auto fp = RunEngine(eng, buf, 30000);
  EXPECT_NEAR(fp.sum_l, 16.021863510142, 1e-9);
  EXPECT_NEAR(fp.sum_r, 10.579624568114, 1e-9);
  EXPECT_NEAR(fp.energy, 18497.161233245741, 1e-7);
}

TEST(GranularEngineTest, PoolSizeLimitsConcurrentGrains) {
  auto buf = MakeStereoBuffer(SAMPLE_RATE);
  GranularEngine small;  // default 16
  GranularEngine big(64);
  EXPECT_EQ(small.max_grains(), 16);
  EXPECT_EQ(big.max_grains(), 64);
  small.SetDensity(2);  // 0.5 s grains, so none finish during the test
  big.SetDensity(2);
  int small_ok = 0, big_ok = 0;
  for (int i = 0; i < 40; i++) {
    small_ok += small.LaunchGrain(0, &buf, 2, 1.0, i);
    big_ok += big.LaunchGrain(0, &buf, 2, 1.0, i);
  }
  EXPECT_EQ(small_ok, 16);
  EXPECT_EQ(big_ok, 40);
  EXPECT_EQ(small.active_grains(), 16);
  EXPECT_EQ(big.active_grains(), 40);
}

TEST(GranularEngineTest, GrainDurationIndependentOfDensity) {
  GranularEngine eng;
  eng.SetDensity(10);
  eng.SetGrainDurationFrames(441);
  EXPECT_EQ(eng.grain_duration_frames(), 441);
  EXPECT_EQ(eng.grains_per_sec(), 10);
}

// Peak position of a single grain over a constant (DC) buffer.
int PeakFrame(int env_shape, double skew) {
  std::vector<double> dc(SAMPLE_RATE, 1.0);  // mono
  GranularEngine eng;
  eng.SetGrainDurationFrames(1000);
  eng.SetOverlap(0.5);
  eng.SetEnvShape(env_shape);
  eng.SetAttackSkew(skew);
  eng.LaunchGrain(0, &dc, 1, 1.0, 0);
  int peak = 0;
  double best = -1;
  for (int i = 0; i < 1000; i++) {
    double v = eng.SumGrains().left;
    if (v > best + 1e-12) {
      best = v;
      peak = i;
    }
  }
  return peak;
}

TEST(GranularEngineTest, AttackSkewMovesEnvelopePeak) {
  // Hann: the peak sits at the skew point.
  EXPECT_NEAR(PeakFrame(1, 0.5), 500, 2);
  EXPECT_NEAR(PeakFrame(1, 0.1), 100, 2);
  // Tukey with overlap 0.5: attack is 2 * 0.5 * skew of the grain.
  EXPECT_NEAR(PeakFrame(0, 0.1), 100, 2);
  EXPECT_NEAR(PeakFrame(0, 0.5), 500, 2);
}

TEST(GranularEngineTest, ReverseGrainKeepsStereoChannels) {
  // Left channel all +1, right channel all -1.
  std::vector<double> buf(2000);
  for (size_t i = 0; i < buf.size(); i++) buf[i] = (i % 2 == 0) ? 1.0 : -1.0;
  GranularEngine eng;
  eng.SetGrainDurationFrames(200);
  eng.SetOverlap(0.2);
  eng.LaunchGrain(0, &buf, 2, 1.0, 0, /*reverse_mode=*/true);
  for (int i = 0; i < 150; i++) {
    StereoVal v = eng.SumGrains();
    ASSERT_GE(v.left, 0.0) << "frame " << i;
    ASSERT_LE(v.right, 0.0) << "frame " << i;
  }
}

TEST(GranularEngineTest, SprayKeepsStereoChannels) {
  std::vector<double> buf(20000);
  for (size_t i = 0; i < buf.size(); i++) buf[i] = (i % 2 == 0) ? 1.0 : -1.0;
  GranularEngine eng(64);
  eng.SetGrainDurationFrames(100);
  eng.SetSpray(5001);
  for (int g = 0; g < 50; g++) eng.LaunchGrain(0, &buf, 2, 1.0, 0);
  for (int i = 0; i < 90; i++) {
    StereoVal v = eng.SumGrains();
    ASSERT_GE(v.left, 0.0) << "frame " << i;
    ASSERT_LE(v.right, 0.0) << "frame " << i;
  }
}

TEST(GranularEngineTest, NegativePitchPlaysBackwards) {
  // Ramp buffer: value == frame index / size, so the slope shows direction.
  std::vector<double> ramp(10000);
  for (size_t i = 0; i < ramp.size(); i++) ramp[i] = (double)i / ramp.size();
  GranularEngine eng;
  eng.SetGrainDurationFrames(1000);
  eng.SetEnvShape(1);
  eng.LaunchGrain(5000, &ramp, 1, -1.0, 0);
  // Compare raw samples around the flat middle of the Hann window: divide by
  // the window to recover the read value.
  double prev = 0;
  for (int i = 0; i < 1000; i++) {
    StereoVal v = eng.SumGrains();
    double t = (double)(i + 1) / 1000;
    double w = 0.5 * (1.0 - std::cos(2.0 * M_PI * t));
    if (i > 300 && i < 700) {
      double val = v.left / w;
      if (i > 301) EXPECT_LT(val, prev) << "frame " << i;
      prev = val;
    } else if (i == 300) {
      prev = v.left / w;
    }
  }
}

}  // namespace

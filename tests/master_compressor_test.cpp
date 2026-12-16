// cppcheck-suppress-file syntaxError
#include "fx/master_compressor.h"

#include <gtest/gtest.h>

#include <cmath>

namespace {

constexpr double kSr = 44100.0;

double Db(double lin) {
  return 20.0 * std::log10(lin);
}

// Runs a constant-level square wave (+/-amp) through for `ms`, returns the
// last output.
StereoVal Feed(MasterCompressor &c, double amp_l, double amp_r, double ms) {
  StereoVal out{};
  const int n = static_cast<int>(ms * 0.001 * kSr);
  for (int i = 0; i < n; i++) {
    const double s = (i % 2) ? -1.0 : 1.0;
    out = c.Process({amp_l * s, amp_r * s});
  }
  return out;
}

}  // namespace

TEST(MasterCompressorTest, OffIsExactPassthrough) {
  MasterCompressor c(kSr);
  EXPECT_FALSE(c.IsOn());
  for (double v : {0.0, 0.3, -0.9, 1.0}) {
    StereoVal out = c.Process({v, -v});
    EXPECT_EQ(out.left, v);
    EXPECT_EQ(out.right, -v);
  }
  EXPECT_EQ(c.GainReductionDb(), 0.0);
}

TEST(MasterCompressorTest, CurveHardKnee) {
  MasterCompressor c(kSr);
  c.SetParam("threshold", -12);
  c.SetParam("ratio", 4);
  c.SetParam("knee", 0);
  EXPECT_DOUBLE_EQ(c.CurveDb(-20), -20);  // below: untouched
  EXPECT_DOUBLE_EQ(c.CurveDb(-12), -12);  // at threshold
  EXPECT_DOUBLE_EQ(c.CurveDb(0), -9);     // 12 over / 4 = 3 over
  EXPECT_DOUBLE_EQ(c.CurveDb(-4), -10);   // 8 over / 4 = 2 over
}

TEST(MasterCompressorTest, SoftKneeIsSmoothAndMeetsTheLines) {
  MasterCompressor c(kSr);
  c.SetParam("threshold", -12);
  c.SetParam("ratio", 4);
  c.SetParam("knee", 6);
  // Edges of the knee meet the straight lines
  EXPECT_NEAR(c.CurveDb(-15), -15, 1e-9);
  EXPECT_NEAR(c.CurveDb(-9), -12 + 3.0 / 4, 1e-9);
  // Inside: a little reduction, less than the hard knee would give past T
  EXPECT_LT(c.CurveDb(-12), -12);
  EXPECT_GT(c.CurveDb(-12), -12 - 1.0);
  // Never boosts, and never goes backwards
  double prev = c.CurveDb(-30);
  for (double x = -29.5; x <= 0; x += 0.5) {
    double y = c.CurveDb(x);
    EXPECT_LE(y, x + 1e-12);
    EXPECT_GT(y, prev);
    prev = y;
  }
}

TEST(MasterCompressorTest, SteadyStateMatchesTheCurve) {
  MasterCompressor c(kSr);
  c.SetParam("on", 1);
  c.SetParam("threshold", -12);
  c.SetParam("ratio", 4);
  c.SetParam("knee", 0);
  // 0.5 = -6 dBFS: 6 over -> 1.5 over -> output -10.5 dB, GR -4.5 dB
  StereoVal out = Feed(c, 0.5, 0.5, 2000);
  EXPECT_NEAR(Db(std::abs(out.left)), -10.5, 0.05);
  EXPECT_NEAR(c.GainReductionDb(), -4.5, 0.05);
}

TEST(MasterCompressorTest, BelowThresholdIsUnity) {
  MasterCompressor c(kSr);
  c.SetParam("on", 1);
  c.SetParam("threshold", -12);
  c.SetParam("knee", 0);
  StereoVal out = Feed(c, 0.1, 0.1, 500);  // -20 dB
  EXPECT_NEAR(std::abs(out.left), 0.1, 1e-6);
  EXPECT_NEAR(c.GainReductionDb(), 0.0, 1e-6);
}

TEST(MasterCompressorTest, StereoLinkedOnTheLouderSide) {
  MasterCompressor c(kSr);
  c.SetParam("on", 1);
  c.SetParam("threshold", -12);
  c.SetParam("ratio", 4);
  c.SetParam("knee", 0);
  // Loud only on the right: both sides get the same gain
  StereoVal out = Feed(c, 0.05, 0.5, 2000);
  const double gl = std::abs(out.left) / 0.05;
  const double gr = std::abs(out.right) / 0.5;
  EXPECT_NEAR(gl, gr, 1e-9);
  EXPECT_NEAR(Db(gr), -4.5, 0.05);
}

TEST(MasterCompressorTest, MakeupAndParallelMix) {
  MasterCompressor c(kSr);
  c.SetParam("on", 1);
  c.SetParam("threshold", -12);
  c.SetParam("ratio", 4);
  c.SetParam("knee", 0);
  c.SetParam("makeup", 4.5);
  StereoVal out = Feed(c, 0.5, 0.5, 2000);
  EXPECT_NEAR(std::abs(out.left), 0.5, 0.005);  // makeup cancels the GR

  c.SetParam("makeup", 0);
  c.SetParam("mix", 0.5);
  out = Feed(c, 0.5, 0.5, 2000);
  const double wet = 0.5 * std::pow(10.0, -4.5 / 20.0);
  EXPECT_NEAR(std::abs(out.left), 0.5 * 0.5 + 0.5 * wet, 0.005);
}

TEST(MasterCompressorTest, ReleasesWhenTheLevelDrops) {
  MasterCompressor c(kSr);
  c.SetParam("on", 1);
  c.SetParam("threshold", -12);
  c.SetParam("ratio", 4);
  c.SetParam("release", 100);
  Feed(c, 0.9, 0.9, 1000);
  EXPECT_LT(c.GainReductionDb(), -3.0);
  Feed(c, 0.01, 0.01, 1000);  // 10 release time constants
  EXPECT_GT(c.GainReductionDb(), -0.01);
}

TEST(MasterCompressorTest, SwitchingOnAndOffDoesNotJump) {
  MasterCompressor c(kSr);
  c.SetParam("threshold", -30);
  c.SetParam("ratio", 10);
  c.SetParam("attack", 0.1);
  // Steady loud DC so any jump in gain shows as a jump in output
  double prev = c.Process({0.8, 0.8}).left;
  c.SetParam("on", 1);
  double max_step = 0;
  for (int i = 0; i < 4000; i++) {
    double v = c.Process({0.8, 0.8}).left;
    max_step = std::max(max_step, std::abs(v - prev));
    prev = v;
  }
  c.SetParam("on", 0);
  for (int i = 0; i < 4000; i++) {
    double v = c.Process({0.8, 0.8}).left;
    max_step = std::max(max_step, std::abs(v - prev));
    prev = v;
  }
  // The full change is ~0.75; a 10 ms ramp spreads it over ~441 samples
  EXPECT_LT(max_step, 0.01);
  EXPECT_NEAR(prev, 0.8, 1e-12);  // fully bypassed again
}

TEST(MasterCompressorTest, RejectsBadParams) {
  MasterCompressor c(kSr);
  EXPECT_FALSE(c.SetParam("threshold", 5));
  EXPECT_FALSE(c.SetParam("ratio", 0.5));
  EXPECT_FALSE(c.SetParam("attack", 0));
  EXPECT_FALSE(c.SetParam("release", 5000));
  EXPECT_FALSE(c.SetParam("mix", 2));
  EXPECT_FALSE(c.SetParam("wobble", 1));
  EXPECT_TRUE(c.SetParam("thresh", -20));
  EXPECT_TRUE(c.SetParam("knee", 0));
  EXPECT_DOUBLE_EQ(c.CurveDb(-14), -17);  // new threshold, default ratio 2
}

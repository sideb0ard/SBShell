// cppcheck-suppress-file syntaxError
#include "fx/stereodelay.h"

#include <gtest/gtest.h>

#include <cmath>

namespace {

constexpr double kFreq = 220.0;
// Largest step a full-scale 220Hz sine makes between two samples.
const double kSineMaxStep = 2.0 * M_PI * kFreq / SAMPLE_RATE;

class StereoDelayTest : public ::testing::Test {
 protected:
  // Runs n samples of a sine through the delay and returns the largest
  // sample-to-sample jump in the left output.
  double Run(int n) {
    double max_step = 0;
    for (int i = 0; i < n; i++, t_++) {
      double s = sin(2.0 * M_PI * kFreq * t_ / SAMPLE_RATE);
      StereoVal out = delay_.Process({s, s});
      if (t_ > 0) max_step = std::max(max_step, std::fabs(out.left - last_));
      last_ = out.left;
    }
    return max_step;
  }

  StereoDelay delay_;
  long t_{0};
  double last_{0};
};

TEST_F(StereoDelayTest, DelayTimeChangeDoesNotClick) {
  delay_.SetParam("mx", 1.0);  // fully wet, so the jump isn't masked
  delay_.SetParam("ms", 100);
  Run(SAMPLE_RATE);  // let the buffer fill and the fade settle

  for (double ms : {333.0, 17.0, 250.0}) {
    delay_.SetParam("ms", ms);
    EXPECT_LT(Run(SAMPLE_RATE / 2), kSineMaxStep * 2) << "ms -> " << ms;
  }
}

TEST_F(StereoDelayTest, RapidDelayTimeChangesDoNotClick) {
  delay_.SetParam("mx", 1.0);
  delay_.SetParam("ms", 100);
  Run(SAMPLE_RATE);

  // Changes arriving mid-fade are queued rather than jumping.
  for (int i = 0; i < 20; i++) {
    delay_.SetParam("ms", 50 + (i * 37) % 300);
    EXPECT_LT(Run(100), kSineMaxStep * 2) << "change " << i;
  }
}

TEST_F(StereoDelayTest, FeedbackChangeDoesNotClick) {
  // Constant input: the steady output is flat, so any step is a click.
  auto run_dc = [&](int n) {
    double max_step = 0;
    for (int i = 0; i < n; i++) {
      StereoVal out = delay_.Process({0.5, 0.5});
      max_step = std::max(max_step, std::fabs(out.left - last_));
      last_ = out.left;
    }
    return max_step;
  };
  delay_.SetParam("mx", 1.0);
  delay_.SetParam("ms", 100);
  run_dc(SAMPLE_RATE);

  // An instant 0 -> 90% jump would step the output by 0.45.
  delay_.SetParam("fb", 90);
  EXPECT_LT(run_dc(SAMPLE_RATE), 0.01);
  delay_.SetParam("fb", 0);
  EXPECT_LT(run_dc(SAMPLE_RATE), 0.01);
}

TEST_F(StereoDelayTest, SettlesOnNewDelayTime) {
  delay_.SetParam("mx", 1.0);
  delay_.SetParam("ms", 100);
  Run(SAMPLE_RATE);
  delay_.SetParam("ms", 200);
  Run(SAMPLE_RATE / 10);  // well past the 20ms fade

  // Fully wet output should now be the input from exactly 200ms ago.
  const long delay_samples = SAMPLE_RATE / 5;
  for (int i = 0; i < 100; i++, t_++) {
    double s = sin(2.0 * M_PI * kFreq * t_ / SAMPLE_RATE);
    StereoVal out = delay_.Process({s, s});
    double expected =
        sin(2.0 * M_PI * kFreq * (t_ - delay_samples) / SAMPLE_RATE);
    EXPECT_NEAR(out.left, expected, 1e-6);
  }
}

}  // namespace

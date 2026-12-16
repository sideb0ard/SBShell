// cppcheck-suppress-file syntaxError
#include "dsp/pitch_detect.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <random>
#include <vector>

using SBAudio::DetectPitch;

namespace {

constexpr int kSr = 44100;

double MidiToHz(double midi) {
  return 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
}

// Stereo tone: `harmonics` partials at 1/k amplitude (a saw-ish timbre),
// optionally with the fundamental removed.
std::vector<double> Tone(double hz, double seconds, int harmonics = 1,
                         bool drop_fundamental = false) {
  const int frames = static_cast<int>(seconds * kSr);
  std::vector<double> buf(frames * 2);
  for (int i = 0; i < frames; i++) {
    double s = 0.0;
    for (int k = drop_fundamental ? 2 : 1; k <= harmonics; k++)
      s += std::sin(2.0 * M_PI * hz * k * i / kSr) / k;
    buf[i * 2] = buf[i * 2 + 1] = 0.4 * s;
  }
  return buf;
}

TEST(PitchDetectTest, SineAcrossTheRange) {
  for (int midi : {33, 40, 45, 52, 57, 60, 64, 69, 76, 81, 88}) {
    auto g = DetectPitch(Tone(MidiToHz(midi), 1.0), 2, kSr);
    ASSERT_TRUE(g.found) << midi;
    EXPECT_NEAR(g.midi, midi, 0.1) << midi;
    EXPECT_GT(g.confidence, 0.9) << midi;
  }
}

TEST(PitchDetectTest, HarmonicRichToneIsNotAnOctaveOff) {
  for (int midi : {36, 45, 57, 64}) {
    auto g = DetectPitch(Tone(MidiToHz(midi), 1.0, 12), 2, kSr);
    ASSERT_TRUE(g.found) << midi;
    EXPECT_NEAR(g.midi, midi, 0.1) << midi;
  }
}

TEST(PitchDetectTest, MissingFundamentalStillHeardAtTheFundamental) {
  // Partials 2..8 of 110 Hz: we hear (and it should report) A2.
  auto g = DetectPitch(Tone(110.0, 1.0, 8, /*drop_fundamental=*/true), 2, kSr);
  ASSERT_TRUE(g.found);
  EXPECT_NEAR(g.midi, 45, 0.2);
}

TEST(PitchDetectTest, DetunedToneReportsFractionalNote) {
  auto g = DetectPitch(Tone(MidiToHz(57.3), 1.0, 6), 2, kSr);
  ASSERT_TRUE(g.found);
  EXPECT_NEAR(g.midi, 57.3, 0.05);
}

TEST(PitchDetectTest, NoiseAndSilenceGiveNoGuess) {
  std::mt19937 rng(7);
  std::uniform_real_distribution<double> d(-0.5, 0.5);
  std::vector<double> noise(kSr * 2);
  for (auto& s : noise) s = d(rng);
  EXPECT_FALSE(DetectPitch(noise, 2, kSr).found);
  EXPECT_FALSE(DetectPitch(std::vector<double>(kSr * 2, 0.0), 2, kSr).found);
  EXPECT_FALSE(DetectPitch({}, 2, kSr).found);
  EXPECT_FALSE(DetectPitch(std::vector<double>(100, 0.1), 2, kSr).found);
}

TEST(PitchDetectTest, QuietTailDoesNotChangeTheAnswer) {
  // A note followed by a long near-silent noisy tail.
  auto buf = Tone(MidiToHz(50), 0.5, 4);
  std::mt19937 rng(3);
  std::uniform_real_distribution<double> d(-0.001, 0.001);
  for (int i = 0; i < kSr * 2; i++) buf.push_back(d(rng));
  auto g = DetectPitch(buf, 2, kSr);
  ASSERT_TRUE(g.found);
  EXPECT_NEAR(g.midi, 50, 0.1);
  EXPECT_LT(g.windows_heard, 24);
}

TEST(PitchDetectTest, MonoInput) {
  auto stereo = Tone(MidiToHz(62), 0.5);
  std::vector<double> mono(stereo.size() / 2);
  for (size_t i = 0; i < mono.size(); i++) mono[i] = stereo[i * 2];
  auto g = DetectPitch(mono, 1, kSr);
  ASSERT_TRUE(g.found);
  EXPECT_NEAR(g.midi, 62, 0.1);
}

// Sum of partials with given frequencies and amplitudes, optionally decaying.
std::vector<double> Partials(const std::vector<std::pair<double, double>>& p,
                             double seconds, double decay_per_sec = 0.0) {
  const int frames = static_cast<int>(seconds * kSr);
  std::vector<double> buf(frames * 2);
  for (int i = 0; i < frames; i++) {
    double s = 0.0;
    for (auto [hz, amp] : p) s += amp * std::sin(2.0 * M_PI * hz * i / kSr);
    s *= 0.2 * std::exp(-decay_per_sec * i / kSr);
    buf[i * 2] = buf[i * 2 + 1] = s;
  }
  return buf;
}

TEST(PitchDetectTest, WindowsAnOctaveApartStillAgreeOnTheNote) {
  // Alternating A2 and A1 halves of a second: the note is A either way.
  std::vector<double> buf;
  for (int k = 0; k < 4; k++) {
    auto part = Tone(MidiToHz(k % 2 ? 33 : 45), 0.5, 6);
    buf.insert(buf.end(), part.begin(), part.end());
  }
  auto g = DetectPitch(buf, 2, kSr);
  ASSERT_TRUE(g.found);
  EXPECT_NEAR(std::fmod(g.midi, 12.0), 9.0, 0.1);  // A
  EXPECT_GT(g.confidence, 0.8);
}

TEST(PitchDetectTest, DetunedSupersawGivesTheCentreNote) {
  // Seven saws spread +-20 cents around D3, like a supersaw pad.
  std::vector<std::pair<double, double>> p;
  for (int v = -3; v <= 3; v++) {
    const double hz = MidiToHz(50 + v * 0.2 / 3.0);
    for (int k = 1; k <= 10; k++) p.push_back({hz * k, 1.0 / k});
  }
  auto g = DetectPitch(Partials(p, 1.5), 2, kSr);
  ASSERT_TRUE(g.found);
  EXPECT_NEAR(g.midi, 50, 0.3);
}

TEST(PitchDetectTest, MajorChordGivesItsRootNote) {
  // C3 E3 G3 with a few harmonics each: the root is C.
  std::vector<std::pair<double, double>> p;
  for (int note : {48, 52, 55})
    for (int k = 1; k <= 4; k++) p.push_back({MidiToHz(note) * k, 1.0 / k});
  auto g = DetectPitch(Partials(p, 1.5), 2, kSr);
  ASSERT_TRUE(g.found);
  EXPECT_EQ(g.method, SBAudio::PitchGuess::Method::kChord);
  EXPECT_NEAR(g.midi, 48, 0.01) << g.midi;
  EXPECT_LE(g.confidence, 0.6);
}

TEST(PitchDetectTest, MinorChordGivesItsRootNote) {
  // A2 C3 E3: A minor.
  std::vector<std::pair<double, double>> p;
  for (int note : {45, 48, 52})
    for (int k = 1; k <= 4; k++) p.push_back({MidiToHz(note) * k, 1.0 / k});
  auto g = DetectPitch(Partials(p, 1.5), 2, kSr);
  ASSERT_TRUE(g.found);
  EXPECT_NEAR(std::fmod(g.midi, 12.0), 9.0, 0.15) << g.midi;  // A
}

TEST(PitchDetectTest, ClearNotesUseThePitchMethod) {
  auto g = DetectPitch(Tone(MidiToHz(57), 1.0, 6), 2, kSr);
  EXPECT_EQ(g.method, SBAudio::PitchGuess::Method::kPitch);
}

TEST(PitchDetectTest, DecayingPluckIsFound) {
  std::vector<std::pair<double, double>> p;
  for (int k = 1; k <= 8; k++) p.push_back({MidiToHz(43) * k, 1.0 / k});
  auto g = DetectPitch(Partials(p, 1.0, 3.0), 2, kSr);
  ASSERT_TRUE(g.found);
  EXPECT_NEAR(g.midi, 43, 0.1);
}

TEST(PitchDetectTest, FastEnoughForLoadTime) {
  auto buf = Tone(MidiToHz(45), 30.0, 8);  // a 30 s sample
  auto start = std::chrono::steady_clock::now();
  auto g = DetectPitch(buf, 2, kSr);
  auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start)
                .count();
  EXPECT_TRUE(g.found);
  std::cout << "DetectPitch on 30 s stereo: " << ms << " ms\n";
  EXPECT_LT(ms, 250);
}

}  // namespace

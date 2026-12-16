// cppcheck-suppress-file syntaxError
#include "freqview.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <string>
#include <vector>

#include "dsp/sbfft.h"

namespace {

constexpr double kSampleRate = 44100.0;
constexpr int kN = 2048;
constexpr double kHzPerBin = kSampleRate / kN;
constexpr double kLo = 30.0;
constexpr double kHi = 16000.0;

// dB bins for a Hann-windowed sine, scaled like Mixer::Spectrum.
std::vector<double> SineBinsDb(double hz, double amp) {
  std::vector<std::complex<double>> frame(kN);
  for (int n = 0; n < kN; n++) {
    double hann = 0.5 - 0.5 * std::cos(2.0 * M_PI * n / kN);
    frame[n] = {amp * std::sin(2.0 * M_PI * hz * n / kSampleRate) * hann, 0.0};
  }
  FFT(frame);
  std::vector<double> db(kN / 2 + 1);
  for (size_t k = 0; k < db.size(); k++)
    db[k] = 20.0 * std::log10(std::abs(frame[k]) / (kN / 4.0) + 1e-9);
  return db;
}

int LoudestColumn(const std::vector<double> &levels) {
  return static_cast<int>(std::max_element(levels.begin(), levels.end()) -
                          levels.begin());
}

// Visible character count of a row (ignores ANSI codes, counts UTF-8 chars).
int VisibleCols(const std::string &row) {
  int cols = 0;
  for (size_t i = 0; i < row.size();) {
    if (row[i] == '\033') {
      while (i < row.size() && row[i] != 'm') i++;
      i++;
      continue;
    }
    unsigned char c = row[i];
    i += c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    cols++;
  }
  return cols;
}

}  // namespace

TEST(FreqviewTest, SinePeaksInTheRightColumn) {
  const int cols = 72;
  for (double hz : {60.0, 440.0, 1000.0, 5000.0}) {
    auto levels = freqview::ColumnLevels(SineBinsDb(hz, 0.5), kHzPerBin, cols,
                                         kLo, kHi, -72.0, 0.0);
    ASSERT_EQ(static_cast<int>(levels.size()), cols);
    int col = LoudestColumn(levels);
    double col_hz = freqview::ColumnHz(col, cols, kLo, kHi);
    // Within about a column's width (log spacing: ~9% per column here)
    EXPECT_NEAR(std::log2(col_hz / hz), 0.0, 0.2) << hz << " Hz";
    EXPECT_GT(levels[col], 0.7) << hz << " Hz";
  }
}

TEST(FreqviewTest, SilenceIsEmptyAndLoudIsClamped) {
  std::vector<double> silent(kN / 2 + 1, -200.0);
  for (double v :
       freqview::ColumnLevels(silent, kHzPerBin, 40, kLo, kHi, -72.0, 3.0))
    EXPECT_EQ(v, 0.0);
  std::vector<double> loud(kN / 2 + 1, 20.0);
  for (double v :
       freqview::ColumnLevels(loud, kHzPerBin, 40, kLo, kHi, -72.0, 3.0))
    EXPECT_EQ(v, 1.0);
}

TEST(FreqviewTest, TiltLiftsHighsAndCutsLows) {
  std::vector<double> flat(kN / 2 + 1, -36.0);
  auto levels =
      freqview::ColumnLevels(flat, kHzPerBin, 60, kLo, kHi, -72.0, 3.0);
  EXPECT_LT(levels.front(), 0.5);
  EXPECT_GT(levels.back(), 0.5);
  for (size_t i = 1; i < levels.size(); i++)
    EXPECT_GE(levels[i], levels[i - 1]);
}

TEST(FreqviewTest, BadInputGivesZeros) {
  std::vector<double> bins(kN / 2 + 1, 0.0);
  auto levels = freqview::ColumnLevels(bins, kHzPerBin, 10, kHi, kLo, -72, 0);
  EXPECT_EQ(levels, std::vector<double>(10, 0.0));
  EXPECT_TRUE(
      freqview::ColumnLevels(bins, kHzPerBin, 0, kLo, kHi, -72, 0).empty());
}

TEST(FreqviewTest, AxisLabelsFitAndDontTouch) {
  for (int cols : {16, 40, 72, 200}) {
    std::string axis = freqview::AxisLabels(cols, kLo, kHi);
    ASSERT_EQ(static_cast<int>(axis.size()), cols);
    // Labels are separated by at least one space: no "1k2k"-style joins
    for (size_t i = 0; i + 1 < axis.size(); i++) {
      if (axis[i] == 'k') {
        EXPECT_EQ(axis[i + 1], ' ') << "label runs on at col " << i;
      }
    }
  }
  std::string wide = freqview::AxisLabels(72, kLo, kHi);
  EXPECT_NE(wide.find("100"), std::string::npos);
  EXPECT_NE(wide.find("1k"), std::string::npos);
  EXPECT_NE(wide.find("10k"), std::string::npos);
  // Low labels sit left of high ones
  EXPECT_LT(wide.find("100"), wide.find("1k"));
  EXPECT_LT(wide.find("1k"), wide.find("10k"));
}

TEST(FreqviewTest, ChartRowsShapeAndFill) {
  std::vector<double> levels = {0.0, 0.5, 1.0};
  std::vector<double> peaks = {0.9, 0.5, 1.0};
  auto rows = freqview::ChartRows(levels, peaks, 4);
  ASSERT_EQ(rows.size(), 4u);
  for (const auto &row : rows) EXPECT_EQ(VisibleCols(row), 3);
  // Full bar reaches the top row; the empty bar's peak marker shows there too
  EXPECT_NE(rows[0].find("█"), std::string::npos);
  EXPECT_NE(rows[0].find("▔"), std::string::npos);
  // Half bar fills the bottom two rows only
  int full_blocks_bottom = 0;
  for (size_t p = rows[3].find("█"); p != std::string::npos;
       p = rows[3].find("█", p + 1))
    full_blocks_bottom++;
  EXPECT_EQ(full_blocks_bottom, 2);
}

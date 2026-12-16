#include "freqview.h"

#include <defjams.h>

#include <algorithm>
#include <cmath>
#include <mutex>

namespace freqview {

namespace {

std::mutex state_mutex;
bool is_open = false;
int cur_src = 0;
std::string cur_name;

// Left edge of column i (i == num_cols gives the right edge of the last).
double EdgeHz(int i, int num_cols, double lo_hz, double hi_hz) {
  return lo_hz * std::pow(hi_hz / lo_hz, static_cast<double>(i) / num_cols);
}

std::string HzLabel(double hz) {
  if (hz >= 1000) {
    double k = hz / 1000.0;
    char buf[16];
    if (k == std::floor(k))
      snprintf(buf, sizeof(buf), "%.0fk", k);
    else
      snprintf(buf, sizeof(buf), "%.1fk", k);
    return buf;
  }
  return std::to_string(static_cast<int>(hz));
}

}  // namespace

void Open(int src, const std::string &name) {
  std::lock_guard<std::mutex> lock(state_mutex);
  is_open = true;
  cur_src = src;
  cur_name = name;
}

void Close() {
  std::lock_guard<std::mutex> lock(state_mutex);
  is_open = false;
}

bool Current(int *src, std::string *name) {
  std::lock_guard<std::mutex> lock(state_mutex);
  if (!is_open) return false;
  if (src) *src = cur_src;
  if (name) *name = cur_name;
  return true;
}

double ColumnHz(int col, int num_cols, double lo_hz, double hi_hz) {
  return std::sqrt(EdgeHz(col, num_cols, lo_hz, hi_hz) *
                   EdgeHz(col + 1, num_cols, lo_hz, hi_hz));
}

std::vector<double> ColumnLevels(const std::vector<double> &bins_db,
                                 double hz_per_bin, int num_cols, double lo_hz,
                                 double hi_hz, double floor_db,
                                 double tilt_db_per_oct) {
  const int last_bin = static_cast<int>(bins_db.size()) - 1;
  if (num_cols <= 0 || last_bin < 2 || hz_per_bin <= 0 || lo_hz <= 0 ||
      hi_hz <= lo_hz || floor_db >= 0)
    return std::vector<double>(std::max(num_cols, 0), 0.0);

  std::vector<double> levels(num_cols, 0.0);
  for (int c = 0; c < num_cols; c++) {
    const double f0 = EdgeHz(c, num_cols, lo_hz, hi_hz);
    const double f1 = EdgeHz(c + 1, num_cols, lo_hz, hi_hz);
    const double fc = std::sqrt(f0 * f1);

    // Bins whose centre frequency falls in [f0, f1), skipping DC
    int k0 = std::max(1, static_cast<int>(std::ceil(f0 / hz_per_bin)));
    int k1 =
        std::min(last_bin + 1, static_cast<int>(std::ceil(f1 / hz_per_bin)));

    double db;
    if (k1 > k0) {
      db = bins_db[k0];
      for (int k = k0 + 1; k < k1; k++) db = std::max(db, bins_db[k]);
    } else {
      // Narrower than a bin: interpolate at the column's centre
      double x =
          std::clamp(fc / hz_per_bin, 1.0, static_cast<double>(last_bin));
      int k = std::min(static_cast<int>(x), last_bin - 1);
      double frac = x - k;
      db = bins_db[k] + frac * (bins_db[k + 1] - bins_db[k]);
    }

    db += tilt_db_per_oct * std::log2(fc / 1000.0);
    levels[c] = std::clamp((db - floor_db) / -floor_db, 0.0, 1.0);
  }
  return levels;
}

std::string AxisLabels(int num_cols, double lo_hz, double hi_hz) {
  if (num_cols <= 0) return "";
  std::string line(num_cols, ' ');
  if (lo_hz <= 0 || hi_hz <= lo_hz) return line;

  static const double kMarks[] = {20,   50,   100,  200,   500,
                                  1000, 2000, 5000, 10000, 20000};
  int last_end = -2;  // column just past the previous label
  for (double hz : kMarks) {
    if (hz < lo_hz || hz > hi_hz) continue;
    std::string text = HzLabel(hz);
    const int len = static_cast<int>(text.size());
    if (len > num_cols) continue;
    int pos = static_cast<int>(
        std::lround(num_cols * std::log(hz / lo_hz) / std::log(hi_hz / lo_hz)));
    int start = std::clamp(pos - len / 2, 0, num_cols - len);
    if (start <= last_end) continue;  // keep at least one space between
    line.replace(start, len, text);
    last_end = start + len;
  }
  return line;
}

std::vector<std::string> ChartRows(const std::vector<double> &levels,
                                   const std::vector<double> &peaks,
                                   int height) {
  static const char *kSparks[] = {" ", "▁", "▂", "▃", "▄", "▅", "▆", "▇", "█"};
  height = std::max(height, 1);
  const int n = static_cast<int>(levels.size());

  std::vector<std::string> rows;
  rows.reserve(height);
  for (int line = 0; line < height; line++) {
    const int level = height - 1 - line;  // 0 = bottom row
    const double row_top = static_cast<double>(level + 1) / height;
    const char *bar_color = row_top <= 0.5   ? COOL_COLOR_GREEN
                            : row_top <= 0.8 ? COOL_COLOR_YELLOW
                                             : ANSI_COLOR_RED;
    std::string row;
    const char *cur_color = nullptr;
    auto set_color = [&](const char *color) {
      if (color != cur_color) {
        row += color;
        cur_color = color;
      }
    };

    for (int i = 0; i < n; i++) {
      const double v = std::clamp(levels[i], 0.0, 1.0);
      int eighths = static_cast<int>(std::lround(v * height * 8)) - level * 8;
      eighths = std::clamp(eighths, 0, 8);
      if (eighths > 0) {
        set_color(bar_color);
        row += kSparks[eighths];
        continue;
      }
      // Empty cell: draw the peak marker if the peak sits in this row
      const double p = i < static_cast<int>(peaks.size())
                           ? std::clamp(peaks[i], 0.0, 1.0)
                           : 0.0;
      const int peak_row = std::min(height - 1, static_cast<int>(p * height));
      if (p > 0.0 && peak_row == level) {
        set_color(ANSI_COLOR_WHITE);
        row += "▔";
      } else {
        row += " ";
      }
    }
    row += ANSI_COLOR_RESET;
    rows.push_back(row);
  }
  return rows;
}

}  // namespace freqview

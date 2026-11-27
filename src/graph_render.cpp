#include "graph_render.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace {

// Braille dot bits by [row within cell 0-3][column within cell 0-1].
constexpr uint8_t kDotBits[4][2] = {
    {0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};

// UTF-8 for braille character U+2800 + bits (always 3 bytes).
std::string BrailleChar(uint8_t bits) {
  std::string s(3, '\0');
  s[0] = static_cast<char>(0xE2);
  s[1] = static_cast<char>(0xA0 | (bits >> 6));
  s[2] = static_cast<char>(0x80 | (bits & 0x3F));
  return s;
}

}  // namespace

std::vector<std::string> BrailleGraphRows(const std::vector<double> &vals,
                                          int width, int height) {
  width = std::max(width, 1);
  height = std::max(height, 1);
  const int dots_w = width * 2;
  const int dots_h = height * 4;
  const int n = static_cast<int>(vals.size());

  // cells[row][col] holds the braille bits for that character
  std::vector<std::vector<uint8_t>> cells(height,
                                          std::vector<uint8_t>(width, 0));
  auto set_dot = [&](int x, int y_from_bottom) {
    int y = dots_h - 1 - y_from_bottom;  // from the top
    cells[y / 4][x / 2] |= kDotBits[y % 4][x % 2];
  };

  if (n > 0) {
    int prev_y = -1;
    for (int x = 0; x < dots_w; x++) {
      // Position of this dot column along the values, then interpolate.
      double t = (n == 1 || dots_w == 1)
                     ? 0.0
                     : static_cast<double>(x) * (n - 1) / (dots_w - 1);
      int i = std::min(static_cast<int>(t), n - 1);
      double frac = t - i;
      double a = vals[i];
      double b = vals[std::min(i + 1, n - 1)];
      double v = std::clamp(a + frac * (b - a), 0.0, 1.0);
      int y = static_cast<int>(std::lround(v * (dots_h - 1)));

      if (prev_y < 0 || std::abs(y - prev_y) <= 1) {
        set_dot(x, y);
      } else {
        // Steep: fill this column from just past the previous point to
        // this one, so the line stays connected.
        int step = y > prev_y ? 1 : -1;
        for (int yy = prev_y + step; yy != y + step; yy += step) set_dot(x, yy);
      }
      prev_y = y;
    }
  }

  std::vector<std::string> rows;
  rows.reserve(height);
  for (const auto &row_cells : cells) {
    std::string row;
    for (uint8_t bits : row_cells) row += bits ? BrailleChar(bits) : " ";
    rows.push_back(row);
  }
  return rows;
}

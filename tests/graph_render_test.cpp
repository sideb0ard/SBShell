// cppcheck-suppress-file syntaxError
#include "graph_render.h"

#include <gtest/gtest.h>

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace {

// Decodes BrailleGraphRows output back into dots: grid[y][x], y = 0 at the
// top, 4 dot rows per text row and 2 dot columns per character.
std::vector<std::vector<bool>> Decode(const std::vector<std::string> &rows,
                                      int width) {
  // [row within cell][column within cell] -> bit, as in graph_render.cpp
  const int bits[4][2] = {
      {0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};
  std::vector<std::vector<bool>> grid(rows.size() * 4,
                                      std::vector<bool>(width * 2, false));
  for (size_t r = 0; r < rows.size(); r++) {
    const std::string &row = rows[r];
    int col = 0;
    for (size_t i = 0; i < row.size(); col++) {
      if (row[i] == ' ') {
        i++;
        continue;
      }
      // 3-byte UTF-8 for U+2800 + bits
      int cp = ((row[i] & 0x0F) << 12) | ((row[i + 1] & 0x3F) << 6) |
               (row[i + 2] & 0x3F);
      int b = cp - 0x2800;
      for (int dy = 0; dy < 4; dy++)
        for (int dx = 0; dx < 2; dx++)
          if (b & bits[dy][dx]) grid[r * 4 + dy][col * 2 + dx] = true;
      i += 3;
    }
    EXPECT_EQ(col, width) << "row " << r << " is the wrong width";
  }
  return grid;
}

// Dot rows (from the top) that are set in dot column x.
std::vector<int> DotsInColumn(const std::vector<std::vector<bool>> &grid,
                              int x) {
  std::vector<int> ys;
  for (int y = 0; y < (int)grid.size(); y++)
    if (grid[y][x]) ys.push_back(y);
  return ys;
}

std::vector<double> Sine(int n) {
  std::vector<double> v;
  for (int i = 0; i < n; i++) v.push_back((sin(2 * M_PI * i / n) + 1) / 2);
  return v;
}

TEST(GraphRenderTest, RowsAndWidth) {
  auto rows = BrailleGraphRows(Sine(16), 32, 6);
  ASSERT_EQ(rows.size(), 6u);
  Decode(rows, 32);  // checks every row is 32 characters
}

TEST(GraphRenderTest, FlatLinesSitAtBottomAndTop) {
  auto low = Decode(BrailleGraphRows({0, 0, 0, 0}, 8, 3), 8);
  auto high = Decode(BrailleGraphRows({1, 1, 1, 1}, 8, 3), 8);
  for (int x = 0; x < 16; x++) {
    EXPECT_EQ(DotsInColumn(low, x), std::vector<int>{11}) << x;  // bottom
    EXPECT_EQ(DotsInColumn(high, x), std::vector<int>{0}) << x;  // top
  }
}

TEST(GraphRenderTest, SinePeaksAndDipsInTheRightPlaces) {
  const int width = 32, height = 6;
  auto rows = BrailleGraphRows(Sine(16), width, height);
  for (auto &r : rows) std::cout << "  [" << r << "]\n";
  auto grid = Decode(rows, width);

  // Highest dot is near 1/4 of the way across (sin peak at i=4 of 15),
  // lowest near 3/4 (i=12 of 15).
  int dots_w = width * 2, top_x = -1, bottom_x = -1;
  for (int x = 0; x < dots_w; x++) {
    auto ys = DotsInColumn(grid, x);
    if (ys.empty()) continue;
    if (top_x < 0 && ys.front() == 0) top_x = x;
    if (ys.back() == height * 4 - 1) bottom_x = x;
  }
  EXPECT_NEAR(top_x, dots_w * 4.0 / 15, 3);
  EXPECT_NEAR(bottom_x, dots_w * 12.0 / 15, 3);
}

TEST(GraphRenderTest, LineHasNoGaps) {
  // Steep jumps: each dot column must touch the next one.
  auto grid = Decode(BrailleGraphRows({0, 1, 0, 1, 0}, 10, 4), 10);
  for (int x = 0; x + 1 < 20; x++) {
    auto a = DotsInColumn(grid, x), b = DotsInColumn(grid, x + 1);
    ASSERT_FALSE(a.empty()) << x;
    ASSERT_FALSE(b.empty()) << x + 1;
    int gap = std::max(0, std::max(b.front() - a.back(), a.front() - b.back()));
    EXPECT_LE(gap, 1) << "gap between columns " << x << " and " << x + 1;
  }
}

TEST(GraphRenderTest, EmptyAndOutOfRangeValues) {
  auto empty = BrailleGraphRows({}, 4, 2);
  ASSERT_EQ(empty.size(), 2u);
  EXPECT_EQ(empty[0], "    ");
  // Values outside 0-1 are clamped to the bottom/top rows.
  auto grid = Decode(BrailleGraphRows({-5, 5}, 4, 2), 4);
  EXPECT_EQ(DotsInColumn(grid, 0), std::vector<int>{7});
  EXPECT_EQ(DotsInColumn(grid, 7), std::vector<int>{0});
}

}  // namespace

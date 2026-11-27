#pragma once

#include <string>
#include <vector>

// Draws vals (0.0-1.0, clamped) as a line graph made of braille characters,
// `width` characters wide and `height` rows tall. Each braille character is
// a 2x4 grid of dots, so the line has 2x the horizontal and 4x the vertical
// resolution of plain characters. Values are spread evenly across the width
// and joined with straight lines, so steep parts don't break up into gaps.
//
// Returns `height` rows, top row first, as UTF-8 with no colour codes.
// Empty cells are spaces.
std::vector<std::string> BrailleGraphRows(const std::vector<double> &vals,
                                          int width, int height);

#pragma once

#include <string>
#include <vector>

// freqview(): a full-screen, live spectrum display for studio use. The
// freqview() builtin (eval thread) requests it; the REPL thread notices in
// its readline event hook, takes over the terminal on the alternate screen
// and redraws until Esc / q, or until freqview(false) closes it.
namespace freqview {

// Request the display for a source: a sound generator id, or
// Mixer::kMixSource for the final mix. `name` is shown in the title.
void Open(int src, const std::string &name);
// Close it (no-op if not open).
void Close();
// The current source and name; false if closed.
bool Current(int *src, std::string *name);

// --- Pure helpers (no terminal or audio access), see tests/freqview_test ---

// Maps FFT dB bins (bin k = k * hz_per_bin Hz) onto num_cols log-spaced
// columns from lo_hz to hi_hz, each 0.0-1.0 (floor_db and below -> 0,
// 0 dB -> 1). A column takes the loudest bin inside its range; a column
// narrower than a bin (the bass end) interpolates between the neighbouring
// bins instead, so the low end draws as a curve rather than flat steps.
// tilt_db_per_oct adds that many dB per octave above 1 kHz (and takes it off
// below), so a typical mix, which falls off towards the top, reads level.
std::vector<double> ColumnLevels(const std::vector<double> &bins_db,
                                 double hz_per_bin, int num_cols, double lo_hz,
                                 double hi_hz, double floor_db,
                                 double tilt_db_per_oct);

// Frequency of the centre of column `col` on the same log axis.
double ColumnHz(int col, int num_cols, double lo_hz, double hi_hz);

// A num_cols-wide line of frequency labels ("50", "100", "1k", "10k" ...)
// placed at their columns on the log axis, skipping any that would touch the
// one before. Plain ASCII, exactly num_cols characters.
std::string AxisLabels(int num_cols, double lo_hz, double hi_hz);

// The bar chart rows, top row first: one column per level (0.0-1.0), drawn
// with eighth-block characters and coloured green / yellow / red by height.
// Where a peak (0.0-1.0) sits above its bar, a marker is drawn at the peak.
// Rows contain ANSI colour codes and end with a colour reset.
std::vector<std::string> ChartRows(const std::vector<double> &levels,
                                   const std::vector<double> &peaks,
                                   int height);

}  // namespace freqview

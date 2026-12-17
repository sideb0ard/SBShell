#pragma once

#include <span>
#include <string>

// What a UI can control on each sound generator and effect.
//
// Each class keeps one table of UiDef entries: the `set` name, how to show it
// (group, label, kind, range, choices) and a getter for its current value. The
// same table drives both halves:
//   - CaptureUiParams() copies the current values into a UiState on the audio
//     thread (no allocation: names are string literals).
//   - UiSchemaJson() describes every table once, for jsEQ to build panels from.
// So adding a row to a table is all it takes to get a new control in the UI.
namespace SBAudio {

enum class UiKind {
  kSlider,   // continuous, linear
  kLog,      // continuous, log scale (frequencies, times); min must be > 0
  kInt,      // whole numbers
  kToggle,   // 0 / 1
  kChoice,   // index into `choices`
  kTrigger,  // a button: sends 1, has no value (getter is null)
};

struct UiSpec {
  const char* name;   // the param in `set gen:name value`
  const char* group;  // controls with the same group are shown together
  const char* label;  // short label for the control
  UiKind kind;
  double min;
  double max;
  const char* choices;  // "sine|saw|square" for kChoice, else nullptr
};

template <class T>
struct UiDef {
  UiSpec spec;
  double (*get)(const T&);  // null for kTrigger
};

template <class T>
using UiTable = std::span<const UiDef<T>>;

// Adds each value in `table` to `sink` (anything with AddParam(name, value)).
template <class T, class Sink>
void CaptureUiParams(const T& obj, UiTable<T> table, Sink& sink) {
  for (const auto& d : table)
    if (d.get) sink.AddParam(d.spec.name, d.get(obj));
}

// One table row: a param with a getter, or a trigger (button, no value).
// T is the class, `expr` reads the value from `s` (a const T&).
#define SB_UI_PARAM(T, name, group, label, kind, lo, hi, choices, expr) \
  ::SBAudio::UiDef<T> {                                                 \
    {name, group, label, ::SBAudio::UiKind::kind, lo, hi, choices},     \
        [](const T& s) -> double { return static_cast<double>(expr); }  \
  }
#define SB_UI_TRIGGER(T, name, group, label)                                  \
  ::SBAudio::UiDef<T> {                                                       \
    {name, group, label, ::SBAudio::UiKind::kTrigger, 0, 1, nullptr}, nullptr \
  }

// Shared choice lists, in the order of the enums in defjams.h.
inline constexpr const char kUiOscWaves[] =
    "sine|saw1|saw2|saw3|tri|square|noise|pink noise";
inline constexpr const char kUiLfoWaves[] =
    "sine|saw up|saw down|tri|square|expo|s&h|quant s&h";
inline constexpr const char kUiFilterTypes[] =
    "LPF1|HPF1|LPF2|HPF2|BPF2|BSF2|LPF4|HPF4|BPF4";

// {"type":"schema","gens":{"fmsynth":{"params":[...]},...},
//  "fx":{"delay":{"params":[...]},...}}
// Built once and cached; safe to call from any thread after the first call.
const std::string& UiSchemaJson();

}  // namespace SBAudio

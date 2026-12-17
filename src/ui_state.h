#pragma once

#include <array>
#include <cstddef>
#include <map>
#include <string>

// A generator's state for UIs (the jsEQ panels), in fixed-size storage.
//
// The audio thread fills one (SoundGenerator::CaptureUi) and must not
// allocate, lock or touch sockets while doing so: everything here is plain
// numbers, string literals and char arrays, and the Add* helpers quietly
// drop data that doesn't fit. Another thread turns it into JSON
// (UiStateToJson) and sends it.
namespace SBAudio {

struct UiParam {
  const char* name;  // must be a string literal (static storage)
  double value;
};

struct UiState {
  static constexpr int kMaxParams = 256;  // drumsynth has ~190
  static constexpr int kMaxBufs = 4;
  static constexpr int kMaxBufParams = 12;
  static constexpr int kMaxWaveform = 800;  // FileBuffer::kOverviewPoints
  static constexpr int kMaxNotes = 32;
  static constexpr int kMaxGrains = 256;
  static constexpr int kMaxExtras = 8;
  static constexpr int kMaxGens = 150;  // MAX_NUM_SOUND_GENERATORS
  static constexpr int kFileLen = 128;
  static constexpr int kMaxFx = 20;  // kMaxNumSoundGenFx
  static constexpr int kMaxFxParams = 24;

  enum class Kind { kList, kState };
  Kind kind{Kind::kState};

  // ── kList: the running generators (names are added when serialising) ──
  struct Gen {
    int id;
    const char* gen_type;  // string literal
    bool active;
  };
  std::array<Gen, kMaxGens> gens{};
  int num_gens{0};

  // ── kState: one generator ──
  int id{-1};
  const char* gen_type{""};  // string literal
  bool missing{false};       // no generator with that id

  std::array<UiParam, kMaxParams> params{};
  int num_params{0};

  // Set by generators that fill in samples, notes and grains (the cloud).
  // Without it only params are sent.
  bool detailed{false};

  struct Buf {
    char file[kFileLen];
    std::array<UiParam, kMaxBufParams> params;
    int num_params;
    bool has_detected;
    double detected_midi;
    double detected_confidence;
    const char* detected_method;  // string literal
    std::array<float, kMaxWaveform> waveform;
    int waveform_len;  // 0 = not sent
  };
  std::array<Buf, kMaxBufs> bufs{};
  int num_bufs{0};

  struct Note {
    int midi;
    bool releasing;
  };
  std::array<Note, kMaxNotes> notes{};
  int num_notes{0};

  struct Grain {
    int buf;
    double pos;       // 0–1 of the sample
    double progress;  // 0–1 through the grain
    double gain;
    double pitch_ratio;
  };
  std::array<Grain, kMaxGrains> grains{};
  int num_grains{0};

  bool active{false};

  // The generator's effects, in slot order (fx0, fx1, ...). Sent for every
  // generator, detailed or not.
  struct Fx {
    int slot;
    const char* type;  // string literal, the add_fx name: "delay", ...
    bool enabled;
    std::array<UiParam, kMaxFxParams> params;
    int num_params;
    void AddParam(const char* name, double value) {
      if (num_params < kMaxFxParams) params[num_params++] = {name, value};
    }
  };
  std::array<Fx, kMaxFx> fx{};
  int num_fx{0};

  std::array<UiParam, kMaxExtras> extras{};  // other top-level numbers
  int num_extras{0};

  // Clears the counts for a new capture. Does not touch the arrays' contents.
  void Reset(Kind k);

  void AddGen(int gen_id, const char* type, bool is_active);
  void AddParam(const char* name, double value);
  void AddExtra(const char* name, double value);
  // Null when full. The returned Buf is cleared.
  Buf* AddBuf();
  static void AddBufParam(Buf& b, const char* name, double value);
  // Copies the part of `path` after its last '/', truncating to fit.
  static void SetBufFile(Buf& b, const std::string& path);
  void AddNote(int midi, bool releasing);
  // Null when full. The returned Fx has no params yet.
  Fx* AddFx(int slot, const char* type, bool enabled);
  void AddGrain(int buf, double pos, double progress, double gain,
                double pitch_ratio);
};

// The message a client receives:
//   kList:  {"type":"gens","gens":[{"id","name","gen_type","active"},...]}
//   kState: {"type":"state","id":N,"gen_type":"cloud","state":{...}}
//           or {"type":"state","id":N,"error":"no such generator"}
// names: generator names by id; ids without one are called "s<id>".
std::string UiStateToJson(const UiState& s,
                          const std::map<int, std::string>& names);

// Just the "state" object of a kState message.
std::string UiStateBodyJson(const UiState& s);

}  // namespace SBAudio

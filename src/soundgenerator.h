#pragma once

#include <fx/envelope.h>
#include <fx/fx.h>
#include <stdbool.h>

#include <array>
#include <atomic>
#include <iostream>
#include <map>
#include <mutex>
#include <shared_mutex>

#include "defjams.h"
#include "filebuffer.h"
#include "ui_state.h"

namespace SBAudio {
class SoundGenerator {
 public:
  SoundGenerator();
  virtual ~SoundGenerator() = default;

  virtual StereoVal GenNext(mixer_timing_info tinfo) = 0;

  virtual std::string Info() = 0;
  virtual std::string Status() = 0;

  virtual void SetParam(std::string name, double val) = 0;
  virtual void SetSubParam(int /*id*/, std::string /*name*/, double /*val*/) {};

  virtual void Start();
  virtual void Stop();

  virtual void NoteOn(midi_event ev) {
    (void)ev;
  };
  virtual void NoteOff(midi_event ev) {
    (void)ev;
  };
  virtual void Save(std::string preset_name);
  virtual void LoadPreset(std::string preset_name,
                          std::map<std::string, double> preset) {
    (void)preset_name;
    (void)preset;
  }
  virtual void SavePreset(std::string preset_name,
                          std::map<std::string, double> preset) {
    (void)preset_name;
    (void)preset;
  }
  virtual void Control(midi_event ev) {
    (void)ev;
  };
  virtual void PitchBend(midi_event ev) {
    (void)ev;
  };
  virtual void Randomize() {};
  virtual void AllNotesOff() {};

  virtual void EventNotify(broadcast_event event, mixer_timing_info tinfo);

  virtual void AddBuffer(std::unique_ptr<FileBuffer> /*fb*/){};

  // Copies the generator's state for websocket UIs (jsEQ) into `out`, which
  // has been Reset(). Called on the audio thread: must not allocate or lock,
  // so only use UiState's Add* helpers and string literals. The default
  // sends volume and pan.
  virtual void CaptureUi(UiState& out, bool include_waveform);
  // Adds each effect (fx0, fx1, ...) and its params. Never blocks: if the
  // effects are being changed right now, sends none this time.
  void CaptureFxUi(UiState& out);

  void ParseMidiEvent(midi_event ev, mixer_timing_info tinfo);

  virtual void SetVolume(double val);
  double GetVolume();

  virtual void SetPan(double val);
  double GetPan();

  void SetFxSend(int fx_num, double intensity);

 public:
  sound_generator_type type;

  int soundgen_id_{-1};

  bool active;

  double volume{1.0};  // between 0 and 1.0
  double pan{0.};      // between -1(hard left) and 1(hard right)

  // hard coded - 0: delay 1: reverb 2: distortion
  std::array<double, kMixerNumSendFx> mixer_fx_send_intensity_{0};

  int note_duration_ms_{100};

  std::atomic<int16_t> effects_num{0};  // num of effects
  std::array<std::shared_ptr<Fx>, kMaxNumSoundGenFx> effects_;
  mutable std::shared_mutex
      effects_mutex_;     // Protects effects_ array (read-write lock)
  bool effects_on{true};  // bool

 public:
  void AddFx(std::shared_ptr<Fx>);
  void ClearFx();  // remove all effects, so the next add_fx is fx0 again

  StereoVal Effector(StereoVal val);

  bool IsSynth();
  bool IsStepper();
};

}  // namespace SBAudio

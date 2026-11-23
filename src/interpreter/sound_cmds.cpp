#include <audioutils.h>
#include <drum_synth.h>
#include <fx/basicfilterpass.h>
#include <fx/diffuser.h>
#include <fx/distortion.h>
#include <fx/djeq.h>
#include <fx/dynamics_processor.h>
#include <fx/fx.h>
#include <fx/genz.h>
#include <fx/granulate.h>
#include <fx/lofi_crusher.h>
#include <fx/modfilter.h>
#include <fx/modular_delay.h>
#include <fx/resonator.h>
#include <fx/reverb.h>
#include <fx/stereodelay.h>
#include <fx/transverb.h>
#include <fx/waveform_sculptor.h>
#include <fx/waveshaper.h>
#include <mixer.h>

#include <interpreter/sound_cmds.hpp>
#include <iostream>
#include <memory>

extern std::unique_ptr<Mixer> global_mixr;

namespace interpreter_sound_cmds {

std::vector<std::shared_ptr<Fx>> ParseFXCmd(
    std::vector<std::shared_ptr<object::Object>> &args) {
  int args_size = args.size();
  std::vector<std::shared_ptr<Fx>> fx;
  if (args_size >= 2) {
    std::cout << "PARSEFX\n";

    std::shared_ptr<object::String> str_obj;
    for (size_t i = 1; i < args.size(); i++) {
      str_obj = std::dynamic_pointer_cast<object::String>(args[i]);
      if (str_obj) {
        // LoFiCrusher (replaces bitcrush and decimate)
        if (str_obj->value_ == "lofi" || str_obj->value_ == "lofi_crusher" ||
            str_obj->value_ == "bitcrush" || str_obj->value_ == "decimate") {
          fx.push_back(std::make_unique<LoFiCrusher>());
        } else if (str_obj->value_ == "compressor") {
          fx.push_back(std::make_unique<DynamicsProcessor>());
        } else if (str_obj->value_ == "delay") {
          std::cout << "CREATING DELAY>>>\n";
          fx.push_back(std::make_shared<StereoDelay>());
        } else if (str_obj->value_ == "distort") {
          std::cout << "BOOYA! Distortion all up in this kittycat!\n";
          fx.push_back(std::make_shared<Distortion>());
        } else if (str_obj->value_ == "djeq") {
          fx.push_back(std::make_shared<DjEq>());
        } else if (str_obj->value_ == "filter") {
          fx.push_back(std::make_shared<FilterPass>());
        } else if (str_obj->value_ == "genz") {
          fx.push_back(std::make_shared<GenZ>());
        } else if (str_obj->value_ == "resonator" ||
                   str_obj->value_ == "comb") {
          fx.push_back(std::make_shared<Resonator>());
        } else if (str_obj->value_ == "reverb") {
          fx.push_back(std::make_shared<Reverb>());
        } else if (str_obj->value_ == "transverb") {
          fx.push_back(std::make_shared<Transverb>());
          // Diffuser (replaces nnirror)
        } else if (str_obj->value_ == "diffuser" ||
                   str_obj->value_ == "nnirror" || str_obj->value_ == "nnrrr") {
          fx.push_back(std::make_shared<Diffuser>());
        } else if (str_obj->value_ == "sidechain") {
          if (args.size() > 2) {
            auto soundgen_sidechain_src =
                std::dynamic_pointer_cast<object::SoundGenerator>(args[2]);
            if (soundgen_sidechain_src &&
                global_mixr->IsValidSoundgenNum(
                    soundgen_sidechain_src->soundgen_id_)) {
              auto dp = std::make_shared<DynamicsProcessor>();
              dp->SetExternalSource(soundgen_sidechain_src->soundgen_id_);
              dp->SetDefaultSidechainParams();
              // Optional 4th arg: drum voice name e.g. "bd", "sd", "hh"
              if (args.size() > 3) {
                auto voice_arg =
                    std::dynamic_pointer_cast<object::String>(args[3]);
                if (voice_arg) {
                  static const std::unordered_map<std::string, int>
                      kVoiceNames = {{"bd", 0},  {"sd", 1},  {"cp", 2},
                                     {"hh", 3},  {"oh", 4},  {"fm1", 5},
                                     {"fm2", 6}, {"fm3", 7}, {"lz", 8}};
                  auto it = kVoiceNames.find(voice_arg->value_);
                  if (it != kVoiceNames.end()) dp->SetExternalVoice(it->second);
                }
              }
              fx.push_back(dp);
            }
          }
        } else if (str_obj->value_ == "moddelay") {
          fx.push_back(std::make_shared<ModDelay>());
        } else if (str_obj->value_ == "modfilter") {
          fx.push_back(std::make_shared<ModFilter>());
        } else if (str_obj->value_ == "waveshape") {
          fx.push_back(std::make_shared<WaveShaper>());
        } else if (str_obj->value_ == "granulate" ||
                   str_obj->value_ == "gran") {
          fx.push_back(std::make_shared<Granulate>());
          // WaveformSculptor (replaces geometer)
        } else if (str_obj->value_ == "sculptor" ||
                   str_obj->value_ == "waveform_sculptor" ||
                   str_obj->value_ == "geometer" || str_obj->value_ == "geom") {
          fx.push_back(std::make_shared<WaveformSculptor>());
        }
      }
    }
  }
  return fx;
}

void ParseSynthCmd(std::vector<std::shared_ptr<object::Object>> &args) {
  if (args.size() < 2) return;

  auto soundgen = std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
  if (soundgen) {
    if (global_mixr->IsValidSoundgenNum(soundgen->soundgen_id_)) {
      std::shared_ptr<object::String> str_obj =
          std::dynamic_pointer_cast<object::String>(args[1]);
      if (str_obj) {
        if (args.size() >= 3) {
          auto str_cmd = std::dynamic_pointer_cast<object::String>(args.back());
          if (str_cmd && str_cmd->value_ == "save")
            global_mixr->sound_generators_[soundgen->soundgen_id_]->Save(
                str_obj->value_);
        }
      }
    }
  }
}

void SynthLoadPreset(std::shared_ptr<object::Object> &obj,
                     const std::string &preset_name,
                     const std::map<std::string, double> &preset) {
  auto soundgen = std::dynamic_pointer_cast<object::SoundGenerator>(obj);
  if (soundgen) {
    if (global_mixr->IsValidSoundgenNum(soundgen->soundgen_id_)) {
      global_mixr->sound_generators_[soundgen->soundgen_id_]->LoadPreset(
          preset_name, preset);
    }
  }
}

void DrumPartCmd(std::shared_ptr<object::Object> &obj,
                 const std::string &preset_name, const std::string &part,
                 bool save) {
  auto soundgen = std::dynamic_pointer_cast<object::SoundGenerator>(obj);
  if (!soundgen || !global_mixr->IsValidSoundgenNum(soundgen->soundgen_id_))
    return;
  auto *drum = dynamic_cast<SBAudio::DrumSynth *>(
      global_mixr->sound_generators_[soundgen->soundgen_id_].get());
  if (!drum) {
    std::cerr << (save ? "save" : "load") << "_drum_part: not a drum synth"
              << std::endl;
    return;
  }
  if (save)
    drum->SavePart(preset_name, part);
  else
    drum->LoadPart(preset_name, part);
}

std::vector<int> GetNotesInKey(int root, int scale_type) {
  std::vector<int> notes;

  switch (scale_type) {
    case (0):                      // MAJOR
      notes.push_back(root + 0);   // 1
      notes.push_back(root + 2);   // 2
      notes.push_back(root + 4);   // 3
      notes.push_back(root + 5);   // 4
      notes.push_back(root + 7);   // 5
      notes.push_back(root + 9);   // 6
      notes.push_back(root + 11);  // 7
      notes.push_back(root + 12);  // 8
      break;
    case (1):                      // NATURAL MINOR
      notes.push_back(root + 0);   // 1
      notes.push_back(root + 2);   // 2
      notes.push_back(root + 3);   // 3
      notes.push_back(root + 5);   // 4
      notes.push_back(root + 7);   // 5
      notes.push_back(root + 8);   // 6
      notes.push_back(root + 10);  // 7
      notes.push_back(root + 12);  // 8
      break;
    case (2):                      // HARMONIC MINOR
      notes.push_back(root + 0);   // 1
      notes.push_back(root + 2);   // 2
      notes.push_back(root + 3);   // 3
      notes.push_back(root + 5);   // 4
      notes.push_back(root + 7);   // 5
      notes.push_back(root + 8);   // 6
      notes.push_back(root + 11);  // 7
      notes.push_back(root + 12);  // 8
      break;
    case (3):                      // MELODIC MINOR
      notes.push_back(root + 0);   // 1
      notes.push_back(root + 2);   // 2
      notes.push_back(root + 3);   // 3
      notes.push_back(root + 5);   // 4
      notes.push_back(root + 7);   // 5
      notes.push_back(root + 9);   // 6
      notes.push_back(root + 10);  // 7
      notes.push_back(root + 12);  // 8
      break;
    case (4):  // PHRYGIAN
      notes.push_back(root + 0);
      notes.push_back(root + 1);
      notes.push_back(root + 3);
      notes.push_back(root + 5);
      notes.push_back(root + 7);
      notes.push_back(root + 8);
      notes.push_back(root + 10);
      notes.push_back(root + 12);
      break;
  }

  return notes;
}

std::vector<int> GetNotesInChord(int chord_root, int key, int chord_modifier,
                                 int key_modifier) {
  std::vector<int> notes_in_chord{};
  // validate chord root is in key
  auto is_same_modulo = [&chord_root](int i) {
    return chord_root % 12 == i % 12;
  };
  auto notes_in_key = GetNotesInKey(key % 12, key_modifier);
  bool is_in_key = std::find_if(begin(notes_in_key), end(notes_in_key),
                                is_same_modulo) != std::end(notes_in_key);
  if (is_in_key) {
    int closest_power_of_key = floor(chord_root / 12) * 12 + (key % 12);
    if (closest_power_of_key > chord_root) closest_power_of_key -= 12;
    auto first_octave_in_key =
        GetNotesInKey(closest_power_of_key, key_modifier);
    auto next_octave_in_key =
        GetNotesInKey(closest_power_of_key + 12, key_modifier);
    auto third_octave_in_key =
        GetNotesInKey(closest_power_of_key + 24, key_modifier);
    std::vector<int> all_keys(first_octave_in_key.size() +
                              next_octave_in_key.size() - 1);
    merge(first_octave_in_key.begin(), first_octave_in_key.end(),
          next_octave_in_key.begin() + 1, next_octave_in_key.end(),
          all_keys.begin());
    // Append third octave for 9th chord support
    all_keys.insert(all_keys.end(), third_octave_in_key.begin() + 1,
                    third_octave_in_key.end());

    auto el = std::find(all_keys.begin(), all_keys.end(), chord_root);
    if (el == all_keys.end()) {
      std::cerr << "Something wrong! chord root not found in key.\n";
    } else {
      int idx = el - all_keys.begin();
      assert(all_keys.size() > idx + 4);
      notes_in_chord.push_back(all_keys[idx]);
      notes_in_chord.push_back(all_keys[idx + 2]);
      notes_in_chord.push_back(all_keys[idx + 4]);
      if (chord_modifier == 1)  // seventh
        notes_in_chord.push_back(all_keys[idx + 6]);
      if (chord_modifier == 2)  // seventh inversion
        notes_in_chord.push_back(all_keys[idx + 6] - 12);
      if (chord_modifier == 3)  // root inversion
        notes_in_chord[0] = all_keys[idx] - 12;
      if (chord_modifier == 4)  // power
        notes_in_chord[1] = all_keys[idx] + 12;
      if (chord_modifier == 5) {  // ninth (7th + 9th)
        assert(all_keys.size() > idx + 8);
        notes_in_chord.push_back(all_keys[idx + 6]);
        notes_in_chord.push_back(all_keys[idx + 8]);
      }
    }

  } else {
    std::cerr << "Root:" << chord_root << " is not in the key of " << key
              << std::endl;
  }

  return notes_in_chord;
}

}  // namespace interpreter_sound_cmds

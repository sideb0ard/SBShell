#include <audio_action_queue.h>
#include <audioutils.h>
#include <display_queue.h>
#include <drum_randomizer.h>
#include <freqview.h>
#include <grain_cloud.h>
#include <help.h>
#include <midi_cmds.h>
#include <mixer.h>
#include <utils.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <filesystem>
#include <interpreter/builtins.hpp>
#include <interpreter/evaluator.hpp>
#include <interpreter/sound_cmds.hpp>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <tsqueue.hpp>
#include <unordered_map>
#include <vector>

#include "PerlinNoise.hpp"
#include "filebuffer.h"
#include "midi_device.h"
#include "midi_freq_table.h"

namespace fs = std::filesystem;

extern std::shared_ptr<object::Environment> global_env;
extern std::unique_ptr<Mixer> global_mixr;
extern Tsqueue<std::unique_ptr<AudioActionItem>> audio_queue;
extern Tsqueue<ScheduledDisplayItem> display_queue;
extern Tsqueue<std::string> eval_command_queue;
extern Tsqueue<std::string> repl_queue;
extern Tsqueue<int> audio_reply_queue;
extern siv::PerlinNoise perlinGenerator;

namespace builtin {
thread_local int g_note_bar_anchor = -1;
void SetNoteBarAnchor(int tick) {
  g_note_bar_anchor = tick;
}
}  // namespace builtin

const std::vector<std::string> FILES_TO_IGNORE = {".DS_Store"};

namespace {

bool HasPresets(int sg_type) {
  if (sg_type == SUBSYNTH_TYPE || sg_type == FMSYNTH_TYPE ||
      sg_type == DRUMSYNTH_TYPE)
    return true;
  return false;
}

double GetRandomBetweenNegativeOneAndOne() {
  double f = (double)rand() / RAND_MAX;
  double val = -1 + (f * 2);
  return val;
}

// draw_array / draw_graph: (arr, height, width, "label", at=, row=).
// Always goes through the display queue (drawn on the next tick when
// there's no at=) so it shares row pinning with draw_plot.
std::shared_ptr<object::Object> QueueChartDisplay(
    const std::vector<std::shared_ptr<object::Object>>& args, DisplayType type,
    const char* name) {
  if (args.empty()) return evaluator::NULLL;
  auto arr = std::dynamic_pointer_cast<object::Array>(args[0]);
  if (!arr)
    return evaluator::NewError("%s: first arg must be an array of numbers",
                               name);

  ScheduledDisplayItem item;
  item.type = type;
  for (auto& el : arr->elements_) {
    auto num = std::dynamic_pointer_cast<object::Number>(el);
    item.vals.push_back(num ? num->value_ : 0.0);
  }

  int at_tick = -1;
  int numbers_seen = 0;  // 1st number = height, 2nd = width
  item.width = 0;        // 0 = default, 2 columns per value
  for (int i = 1; i < (int)args.size(); i++) {
    if (auto at_obj = std::dynamic_pointer_cast<object::At>(args[i])) {
      at_tick = (int)at_obj->value_;
    } else if (auto row_obj = std::dynamic_pointer_cast<object::Row>(args[i])) {
      item.row = (int)row_obj->value_;
    } else if (auto num = std::dynamic_pointer_cast<object::Number>(args[i])) {
      if (numbers_seen == 0)
        item.height = std::clamp((int)num->value_, 1, 32);
      else if (numbers_seen == 1)
        item.width = std::clamp((int)num->value_, 1, 1000);
      numbers_seen++;
    } else if (auto l = std::dynamic_pointer_cast<object::String>(args[i])) {
      item.label = l->value_;
    }
  }

  int cur = global_mixr->midi_tick_.load();
  if (at_tick >= 0) {
    int tick_in_bar = cur % PPBAR;
    int bar_start = (tick_in_bar <= PPBAR / 2) ? (cur - tick_in_bar)
                                               : (cur - tick_in_bar + PPBAR);
    item.target_tick = bar_start + at_tick;
    item.bar_pos = at_tick;
  } else {
    item.target_tick = cur;
  }
  display_queue.push(std::move(item));
  return evaluator::NULLL;
}

std::shared_ptr<object::Array> ExtractArrayFromPattern(
    std::array<std::vector<std::shared_ptr<MusicalEvent>>, PPBAR>
        evaluated_pat) {
  auto return_array = std::make_shared<object::Array>(
      std::vector<std::shared_ptr<object::Object>>());

  for (const auto& ep : evaluated_pat) {
    auto midi_tick_array = std::make_shared<object::Array>(
        std::vector<std::shared_ptr<object::Object>>());
    if (!ep.empty()) {
      for (auto p : ep) {
        midi_tick_array->elements_.push_back(
            std::make_shared<object::String>(p->value_));
      }
    }

    return_array->elements_.push_back(midi_tick_array);
  }

  return return_array;
}
std::array<std::vector<int>, PPBAR> ExtractIntsFromEvalPattern(
    std::array<std::vector<std::shared_ptr<MusicalEvent>>, PPBAR>
        evaluated_pat) {
  std::array<std::vector<int>, PPBAR> return_array;

  for (int i = 0; i < PPBAR; ++i) {
    auto ep = evaluated_pat[i];
    if (!ep.empty()) {
      for (auto p : ep) {
        int p_val = 1;
        try {
          p_val = std::stoi(p->value_);
        } catch (...) {
          // expected sometimes.
        }

        return_array[i].push_back(p_val);
      }
    }
  }

  return return_array;
}

std::array<std::vector<std::string>, PPBAR> ExtractStringsFromEvalPattern(
    std::array<std::vector<std::shared_ptr<MusicalEvent>>, PPBAR>
        evaluated_pat) {
  std::array<std::vector<std::string>, PPBAR> return_array;

  for (int i = 0; i < PPBAR; ++i) {
    auto ep = evaluated_pat[i];
    if (!ep.empty()) {
      for (auto p : ep) return_array[i].push_back(p->value_);
    }
  }

  return return_array;
}

bool ShouldIgnore(std::string filename) {
  auto result =
      std::find(begin(FILES_TO_IGNORE), end(FILES_TO_IGNORE), filename);
  if (result == std::end(FILES_TO_IGNORE)) {
    return false;
  }
  return true;
}

std::vector<int> GetMidiNotes(const std::shared_ptr<object::Object>& numz) {
  std::vector<int> midi_nums{};
  auto int_object = std::dynamic_pointer_cast<object::Number>(numz);
  if (int_object) {
    midi_nums.push_back(int_object->value_);
  }

  auto array_object = std::dynamic_pointer_cast<object::Array>(numz);
  if (array_object) {
    for (const auto& e : array_object->elements_) {
      auto element_object = std::dynamic_pointer_cast<object::Number>(e);
      if (element_object) {
        midi_nums.push_back(element_object->value_);
      }
    }
  }
  return midi_nums;
}

void SendMixerActionGeneral(AudioAction action_type, bool val) {
  std::cout << "Sending action type: " << action_type << " - set to " << val
            << std::endl;
  auto action = std::make_unique<AudioActionItem>(action_type);
  action->general_val = val;

  audio_queue.push(std::move(action));
}

void SendMidiMappingShow() {
  std::cout << "sending a midi map SHOW\n";
  auto action = std::make_unique<AudioActionItem>(AudioAction::MIDI_MAP_SHOW);
  audio_queue.push(std::move(action));
}

void SendMidiMapping(int mapped_id, const std::string& mapped_param) {
  std::cout << "sending a midi map\n";
  auto action = std::make_unique<AudioActionItem>(AudioAction::MIDI_MAP);
  action->mapped_id = mapped_id;
  action->mapped_param = mapped_param;
  audio_queue.push(std::move(action));
}

void note_on_at(int sgid, const std::vector<int>& midi_nums,
                int note_start_time, int vel, int dur) {
  auto action =
      std::make_unique<AudioActionItem>(AudioAction::MIDI_NOTE_ON_DELAYED);
  action->soundgen_num = sgid;
  action->notes = midi_nums;
  action->velocity = vel;
  action->duration = dur;
  action->note_start_time = note_start_time;
  action->bar_anchor = builtin::g_note_bar_anchor;
  audio_queue.push(std::move(action));
}
void midi_event_at(int sgid, midi_event ev, int start_time) {
  auto action =
      std::make_unique<AudioActionItem>(AudioAction::RECORDED_MIDI_EVENT);
  action->has_midi_event = true;
  action->event = ev;
  action->mixer_soundgen_idx = sgid;
  action->start_at = start_time;
  audio_queue.push(std::move(action));
}

void note_on(int sgid, const std::vector<int>& midi_nums, int vel, int dur) {
  auto action = std::make_unique<AudioActionItem>(AudioAction::MIDI_NOTE_ON);
  action->soundgen_num = sgid;
  action->notes = midi_nums;
  action->velocity = vel;
  action->duration = dur;
  audio_queue.push(std::move(action));
}

void note_off(int sgid, const std::vector<int>& midi_nums) {
  auto action = std::make_unique<AudioActionItem>(AudioAction::MIDI_NOTE_OFF);
  action->soundgen_num = sgid;
  action->notes = midi_nums;
  audio_queue.push(std::move(action));
}
void note_off_at(int sgid, const std::vector<int>& midi_nums,
                 int note_stop_time) {
  auto action =
      std::make_unique<AudioActionItem>(AudioAction::MIDI_NOTE_OFF_DELAYED);
  action->soundgen_num = sgid;
  action->notes = midi_nums;
  action->note_start_time = note_stop_time;
  audio_queue.push(std::move(action));
}

template <typename T>
std::array<T, 16> ShrinkPatternToStepSequence(
    std::array<std::vector<T>, PPBAR>& pattern) {
  std::array<T, 16> shrunk{};
  for (int i = 0; i < 16; ++i) {
    for (int j = 0; j < 240; ++j) {
      if (pattern[i * 240 + j].size() > 0) shrunk[i] = pattern[i * 240 + j][0];
    }
  }
  return shrunk;
}

std::array<std::vector<int>, PPBAR> ExtractIntsFromObjectArray(
    std::shared_ptr<object::Array> play_pattern) {
  std::array<std::vector<int>, PPBAR> return_pattern;
  for (int i = 0; i < PPBAR; ++i) {
    auto ppattern =
        std::dynamic_pointer_cast<object::Array>(play_pattern->elements_[i]);
    if (ppattern) {
      for (auto item : ppattern->elements_) {
        auto sg_string = std::dynamic_pointer_cast<object::String>(item);
        if (sg_string) {
          int sg_val = 1;
          try {
            sg_val = std::stoi(sg_string->value_);
          } catch (...) {
            // expected sometimes.
          }

          return_pattern[i].push_back(sg_val);
        }
      }
    }
  }
  return return_pattern;
}

void RecursiveScaler(std::array<std::vector<int>, PPBAR>& scaled_pattern,
                     std::shared_ptr<object::Array> play_pattern, int midi_len,
                     int offset) {
  int nlen = play_pattern->elements_.size();
  int pulses_per = midi_len / nlen;

  for (int i = 0; i < nlen; ++i) {
    auto item = play_pattern->elements_[i];
    auto val = std::dynamic_pointer_cast<object::Number>(item);
    if (val) scaled_pattern[offset + i * pulses_per].push_back(val->value_);

    auto aval = std::dynamic_pointer_cast<object::Array>(item);
    if (aval) RecursiveScaler(scaled_pattern, aval, pulses_per, i * pulses_per);
  }
}

template <typename T>
void PrintPattern(std::array<std::vector<T>, PPBAR>& patternn) {
  for (int i = 0; i < PPBAR; ++i) {
    if (patternn[i].size() > 0) {
      for (auto item : patternn[i])
        std::cout << "[" << i << "] " << item << std::endl;
    }
  }
}

std::array<std::vector<int>, PPBAR> ScalePattern(
    std::shared_ptr<object::Array> play_pattern) {
  std::array<std::vector<int>, PPBAR> scaled_pattern;
  int midi_len = PPBAR;
  RecursiveScaler(scaled_pattern, play_pattern, midi_len, 0);

  return scaled_pattern;
}

void play_map_on(std::shared_ptr<object::Object> soundgen,
                 std::shared_ptr<object::Object> pattern_map, int dur,
                 int vel) {
  auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(soundgen);
  if (!sg) return;

  auto play_map = std::dynamic_pointer_cast<object::Hash>(pattern_map);

  if (play_map) {
    for (const auto& [_, hv] : play_map->pairs_) {
      auto k = std::dynamic_pointer_cast<object::Number>(hv.key_);
      auto v = std::dynamic_pointer_cast<object::Number>(hv.value_);
      if (k && v) {
        note_on_at(sg->soundgen_id_, {int(v->value_)}, k->value_, vel, dur);
      }
    }
  }
}

void play_array_on(std::shared_ptr<object::Object> soundgen,
                   std::shared_ptr<object::Object> pattern, float speed,
                   int dur, int vel) {
  auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(soundgen);
  if (!sg) return;

  std::shared_ptr<object::Array> play_pattern;
  auto pat_obj = std::dynamic_pointer_cast<object::Pattern>(pattern);
  if (pat_obj)
    play_pattern = ExtractArrayFromPattern(pat_obj->Eval());
  else
    play_pattern = std::dynamic_pointer_cast<object::Array>(pattern);

  if (play_pattern) {
    std::array<std::vector<int>, PPBAR> live_pattern;

    if (play_pattern->elements_.size() >= PPBAR &&
        play_pattern->elements_[0]->Type() == "ARRAY")
      live_pattern = ExtractIntsFromObjectArray(play_pattern);
    else if (play_pattern->elements_.size() > 0 &&
             play_pattern->elements_[0]->Type() == "NUMBER")
      live_pattern = ScalePattern(play_pattern);

    for (int j = 0; j < speed; ++j) {
      float j_offset = (int)live_pattern.size() / speed * j;

      // PrintPattern(live_pattern);
      for (int i = 0; i < (int)live_pattern.size(); ++i) {
        auto ppattern = live_pattern[i];

        if (ppattern.size() > 0) {
          std::vector<int> midi_nums;
          std::copy_if(ppattern.begin(), ppattern.end(),
                       std::back_inserter(midi_nums),
                       [](int item) { return item > 0; });

          if (midi_nums.size() > 0) {
            float i_offset = i / speed;
            note_on_at(sg->soundgen_id_, midi_nums, j_offset + i_offset, vel,
                       dur);
          }
        }
      }
    }
  }
  auto multi_midi_pat_obj =
      std::dynamic_pointer_cast<object::MidiArray>(pattern);
  if (multi_midi_pat_obj) {
    for (const auto& e : multi_midi_pat_obj->notes_on_) {
      midi_event_at(sg->soundgen_id_, e, e.playback_tick);
    }
    for (const auto& e : multi_midi_pat_obj->control_messages_) {
      midi_event_at(sg->soundgen_id_, e, e.playback_tick);
    }
  }
}

void play_pattern_array(std::shared_ptr<object::Array> play_pattern,
                        float speed, int dur, int vel) {
  if (play_pattern->elements_.size() != PPBAR) return;

  for (int j = 0; j < speed; ++j) {
    float j_offset = PPBAR / speed * j;
    for (int i = 0; i < PPBAR; ++i) {
      float i_offset = i / speed;
      auto ppattern =
          std::dynamic_pointer_cast<object::Array>(play_pattern->elements_[i]);
      if (ppattern) {
        for (auto item : ppattern->elements_) {
          auto sg_string = std::dynamic_pointer_cast<object::String>(item);
          if (sg_string) {
            auto sg_name = sg_string->value_;
            std::stringstream ss;
            ss << "note_on_at(" << sg_name << ", 1, " << j_offset + i_offset
               << ", dur=" << dur << ", vel=" << vel << ")";
            eval_command_queue.push(ss.str());
          }
        }
      }
    }
  }
}

// Assuming this is a Tidal Notation Pattern
void play_array(std::shared_ptr<object::Object> pattern, float speed, int dur,
                int vel) {
  std::shared_ptr<object::Array> play_pattern;
  auto pat_obj = std::dynamic_pointer_cast<object::Pattern>(pattern);
  if (pat_obj)
    play_pattern = ExtractArrayFromPattern(pat_obj->Eval());
  else  // Already Eval()'d
    play_pattern = std::dynamic_pointer_cast<object::Array>(pattern);
  if (play_pattern) {
    if (play_pattern->elements_.size() == PPBAR) {
      play_pattern_array(play_pattern, speed, dur, vel);
      return;
    }
  }
}

std::array<int, 16> BitsFromNumber(int num) {
  std::array<int, 16> bits{};
  for (int i = 0; i < 16; i++) {
    if (num & (1 << i)) {
      bits[15 - i] = 1;
    }
  }
  return bits;
}

std::string HexFromNumber(int num) {
  std::string hex_val{};
  const int mymask = 15;

  // auto bits = BitsFromNumber(mymask);
  // for (const auto &b : bits) {
  //   std::cout << b << " ";
  // }

  for (int i = 0; i < 4; i++) {
    int shiftr = 4 * (3 - i);
    int nibble = (num & (mymask << (shiftr))) >> shiftr;
    if (nibble == 0)
      hex_val.append("0");
    else if (nibble == 1)
      hex_val.append("1");
    else if (nibble == 2)
      hex_val.append("2");
    else if (nibble == 3)
      hex_val.append("3");
    else if (nibble == 4)
      hex_val.append("4");
    else if (nibble == 5)
      hex_val.append("5");
    else if (nibble == 6)
      hex_val.append("6");
    else if (nibble == 7)
      hex_val.append("7");
    else if (nibble == 8)
      hex_val.append("8");
    else if (nibble == 9)
      hex_val.append("9");
    else if (nibble == 10)
      hex_val.append("A");
    else if (nibble == 11)
      hex_val.append("B");
    else if (nibble == 12)
      hex_val.append("C");
    else if (nibble == 13)
      hex_val.append("D");
    else if (nibble == 14)
      hex_val.append("E");
    else if (nibble == 15)
      hex_val.append("F");
    else
      hex_val.append("0");
  }
  return hex_val;
}

}  // namespace

namespace builtin {

std::unordered_map<std::string, std::shared_ptr<object::BuiltIn>> built_ins = {
    {"bits", std::make_shared<object::BuiltIn>(
                 [](std::vector<std::shared_ptr<object::Object>> input)
                     -> std::shared_ptr<object::Object> {
                   if (input.size() != 1)
                     return evaluator::NewError(
                         "Too many arguments for 'bits' - can only accept "
                         "one");

                   auto num_obj =
                       std::dynamic_pointer_cast<object::Number>(input[0]);
                   if (num_obj) {
                     auto bits = BitsFromNumber(int(num_obj->value_));
                     auto bit_array = std::make_shared<object::Array>(
                         std::vector<std::shared_ptr<object::Object>>());
                     auto zero = std::make_shared<object::Number>(0);
                     auto one = std::make_shared<object::Number>(1);
                     for (int i = 0; i < 16; i++) {
                       if (bits[i] == 1) {
                         bit_array->elements_.push_back(one);
                       } else {
                         bit_array->elements_.push_back(zero);
                       }
                     }
                     return bit_array;
                   }
                   return evaluator::NULLL;
                 })},
    {"hex", std::make_shared<object::BuiltIn>(
                [](std::vector<std::shared_ptr<object::Object>> input)
                    -> std::shared_ptr<object::Object> {
                  if (input.size() != 1)
                    return evaluator::NewError(
                        "Too many arguments for 'hex' - can only accept "
                        "one");

                  auto num_obj =
                      std::dynamic_pointer_cast<object::Number>(input[0]);
                  if (num_obj) {
                    auto hex_val = HexFromNumber(int(num_obj->value_));
                    auto hex_string = std::make_shared<object::String>(hex_val);
                    return hex_string;
                  }
                  return evaluator::NULLL;
                })},
    {"len",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() != 1)
             return evaluator::NewError(
                 "Too many arguments for len - can only accept "
                 "one");

           std::shared_ptr<object::String> str_obj =
               std::dynamic_pointer_cast<object::String>(input[0]);
           if (str_obj) {
             return std::make_shared<object::Number>(str_obj->value_.size());
           }

           std::shared_ptr<object::Array> array_obj =
               std::dynamic_pointer_cast<object::Array>(input[0]);
           if (array_obj) {
             return std::make_shared<object::Number>(
                 array_obj->elements_.size());
           }

           std::shared_ptr<object::Hash> map_obj =
               std::dynamic_pointer_cast<object::Hash>(input[0]);
           if (map_obj) {
             return std::make_shared<object::Number>(map_obj->pairs_.size());
           }

           return evaluator::NewError("argument to `len` not supported, got %s",
                                      input[0]->Type());
         })},
    {"keys", std::make_shared<object::BuiltIn>(
                 [](std::vector<std::shared_ptr<object::Object>> input)
                     -> std::shared_ptr<object::Object> {
                   if (input.size() != 1)
                     return evaluator::NewError(
                         "Too many arguments for keys - can only accept "
                         "one");

                   std::shared_ptr<object::Hash> map_obj =
                       std::dynamic_pointer_cast<object::Hash>(input[0]);

                   if (map_obj) {
                     auto return_array = std::make_shared<object::Array>(
                         std::vector<std::shared_ptr<object::Object>>());

                     for (const auto& pair : map_obj->pairs_) {
                       return_array->elements_.push_back(pair.second.key_);
                     }

                     return return_array;
                   }

                   return evaluator::NewError(
                       "argument to `keys` not supported, got %s",
                       input[0]->Type());
                 })},
    {"head", std::make_shared<object::BuiltIn>(
                 [](std::vector<std::shared_ptr<object::Object>> input)
                     -> std::shared_ptr<object::Object> {
                   if (input.size() != 1)
                     return evaluator::NewError(
                         "Too many arguments for len - can only accept "
                         "one");

                   std::shared_ptr<object::Array> array_obj =
                       std::dynamic_pointer_cast<object::Array>(input[0]);
                   if (!array_obj) {
                     return evaluator::NewError(
                         "argument to `head` must be an array - got %s",
                         input[0]->Type());
                   }

                   if (array_obj->elements_.size() > 0)
                     return array_obj->elements_[0];

                   return evaluator::NULLL;
                 })},
    {"floor", std::make_shared<object::BuiltIn>(
                  [](const std::vector<std::shared_ptr<object::Object>>& args)
                      -> std::shared_ptr<object::Object> {
                    if (args.size() != 1)
                      return evaluator::NewError("Need WAN arg for floor!");
                    auto number =
                        std::dynamic_pointer_cast<object::Number>(args[0]);
                    if (number) {
                      int floor_num = floor(number->value_);
                      return std::make_shared<object::Number>(floor_num);
                    }
                    return evaluator::NULLL;
                  })},
    {"log2", std::make_shared<object::BuiltIn>(
                 [](const std::vector<std::shared_ptr<object::Object>>& args)
                     -> std::shared_ptr<object::Object> {
                   if (args.size() != 1)
                     return evaluator::NewError("Need WAN arg for log2!");
                   auto number =
                       std::dynamic_pointer_cast<object::Number>(args[0]);
                   if (number) {
                     int log_2_num = std::log2(number->value_);
                     return std::make_shared<object::Number>(log_2_num);
                   }
                   return evaluator::NULLL;
                 })},
    {"pow", std::make_shared<object::BuiltIn>(
                [](const std::vector<std::shared_ptr<object::Object>>& args)
                    -> std::shared_ptr<object::Object> {
                  if (args.size() != 2)
                    return evaluator::NewError(
                        "pow needs two args - base and exponent!");
                  auto base =
                      std::dynamic_pointer_cast<object::Number>(args[0]);
                  auto exp = std::dynamic_pointer_cast<object::Number>(args[1]);
                  if (base && exp)
                    return std::make_shared<object::Number>(
                        std::pow(base->value_, exp->value_));
                  return evaluator::NULLL;
                })},
    {"take_n",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() != 2)
             return evaluator::NewError(
                 "`take_n` requires two args - an array "
                 "plus a number of values to return.");

           auto number = std::dynamic_pointer_cast<object::Number>(input[1]);

           std::shared_ptr<object::Array> array_obj =
               std::dynamic_pointer_cast<object::Array>(input[0]);
           if (array_obj && number) {
             auto num_to_take =
                 std::min(static_cast<unsigned long>(number->value_),
                          array_obj->elements_.size());

             auto return_array = std::make_shared<object::Array>(
                 std::vector<std::shared_ptr<object::Object>>());

             for (unsigned long i = 0; i < num_to_take; i++) {
               return_array->elements_.push_back(array_obj->elements_[i]);
             }

             return return_array;
           }

           return evaluator::NULLL;
         })},
    {"take_random_n",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() != 2)
             return evaluator::NewError(
                 "`take_random_n` requires two args - an array "
                 "plus a number of values to return.");

           auto number = std::dynamic_pointer_cast<object::Number>(input[1]);

           std::shared_ptr<object::Array> array_obj =
               std::dynamic_pointer_cast<object::Array>(input[0]);
           if (array_obj && number) {
             auto num_to_take =
                 std::min(static_cast<unsigned long>(number->value_),
                          array_obj->elements_.size());

             auto return_array = std::make_shared<object::Array>(
                 std::vector<std::shared_ptr<object::Object>>());

             unsigned int num_taken = 0;
             while (num_taken < num_to_take) {
               auto idx = rand() % array_obj->elements_.size();
               auto it = find(return_array->elements_.begin(),
                              return_array->elements_.end(),
                              array_obj->elements_[idx]);
               if (it != return_array->elements_.end()) {
                 continue;
               }
               return_array->elements_.push_back(array_obj->elements_[idx]);
               ++num_taken;
             }

             return return_array;
           }

           return evaluator::NULLL;
         })},
    {"stepn", std::make_shared<object::BuiltIn>(
                  [](std::vector<std::shared_ptr<object::Object>> input)
                      -> std::shared_ptr<object::Object> {
                    if (input.size() != 1)
                      return evaluator::NewError(
                          "`stepn` requires one arg - a Step Sequencer.");

                    auto step_obj =
                        std::dynamic_pointer_cast<object::StepSequencer>(
                            input[0]);

                    if (step_obj) {
                      double retval = step_obj->steppa_.GenNext();
                      return std::make_shared<object::Number>(retval);
                    }

                    return evaluator::NULLL;
                  })},
    {"sched",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() != 5)
             return evaluator::NewError(
                 "`sched` requires 5 arg - when, start_val, end_val, "
                 "time_to_take and action_to_take(string).");

           auto when = std::dynamic_pointer_cast<object::Number>(args[0]);
           auto start_val = std::dynamic_pointer_cast<object::Number>(args[1]);
           auto end_val = std::dynamic_pointer_cast<object::Number>(args[2]);
           auto time_taken = std::dynamic_pointer_cast<object::Number>(args[3]);
           auto action_to_take =
               std::dynamic_pointer_cast<object::String>(args[4]);

           if (when && start_val && end_val && time_taken && action_to_take) {
             Action action = Action(start_val->value_, end_val->value_,
                                    time_taken->value_, action_to_take->value_);
             global_mixr->ScheduleAction(when->value_, action);
           }
           return evaluator::NULLL;
         })},
    {"is_in",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() != 2)
             return evaluator::NewError(
                 "`is_in` requires two args - an array "
                 "plus an item to find. It will return a boolean to answer if "
                 "item is in array.");

           auto item = input[1];

           std::shared_ptr<object::Array> array_obj =
               std::dynamic_pointer_cast<object::Array>(input[0]);

           if (item && array_obj) {
             for (const auto& e : array_obj->elements_) {
               if (item->Inspect() == e->Inspect()) {
                 return std::make_shared<object::Boolean>(true);
               }
             }
             return std::make_shared<object::Boolean>(false);
           }

           return evaluator::NULLL;
         })},
    {"incr",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() != 3)
             return evaluator::NewError(
                 "Too many arguments for incr - need three - "
                 "number to "
                 "incr, min and max");
           auto number = std::dynamic_pointer_cast<object::Number>(args[0]);
           auto min = std::dynamic_pointer_cast<object::Number>(args[1]);
           auto max = std::dynamic_pointer_cast<object::Number>(args[2]);
           if (number && min && max) {
             int incr_num = number->value_;
             incr_num++;
             if (incr_num >= max->value_) {
               incr_num = min->value_;
             }
             return std::make_shared<object::Number>(incr_num);
           }
           return evaluator::NULLL;
         })},
    {"rincr",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() != 3)
             return evaluator::NewError(
                 "Too many arguments for incr - need three - "
                 "number to "
                 "incr, min and max");
           auto number = std::dynamic_pointer_cast<object::Number>(args[0]);
           auto min = std::dynamic_pointer_cast<object::Number>(args[1]);
           auto max = std::dynamic_pointer_cast<object::Number>(args[2]);
           if (number && min && max) {
             int incr_num = number->value_;
             incr_num--;
             if (incr_num < min->value_) {
               incr_num = max->value_ - 1;
             }
             return std::make_shared<object::Number>(incr_num);
           }
           return evaluator::NULLL;
         })},
    {"dincr",  // drunk incr
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() != 3)
             return evaluator::NewError(
                 "Too many arguments for incr - need three - "
                 "number to "
                 "incr, min and max");
           auto number = std::dynamic_pointer_cast<object::Number>(args[0]);
           auto min = std::dynamic_pointer_cast<object::Number>(args[1]);
           auto max = std::dynamic_pointer_cast<object::Number>(args[2]);
           if (number && min && max) {
             int incr_num = number->value_;
             if (rand() % 100 > 50) {
               incr_num++;
             } else {
               incr_num--;
             }
             if (incr_num >= max->value_) {
               incr_num = min->value_;
             }
             if (incr_num < min->value_) {
               incr_num = max->value_;
             }
             return std::make_shared<object::Number>(incr_num);
           }
           return evaluator::NULLL;
         })},
    {"tail", std::make_shared<object::BuiltIn>(
                 [](std::vector<std::shared_ptr<object::Object>> input)
                     -> std::shared_ptr<object::Object> {
                   if (input.size() != 1)
                     return evaluator::NewError(
                         "Too many arguments for `tail` - can only "
                         "accept one");

                   std::shared_ptr<object::Array> array_obj =
                       std::dynamic_pointer_cast<object::Array>(input[0]);
                   if (!array_obj) {
                     return evaluator::NewError(
                         "argument to `tail` must be an array - got %s",
                         input[0]->Type());
                   }

                   int len_elems = array_obj->elements_.size();
                   if (len_elems > 0) {
                     auto return_array = std::make_shared<object::Array>(
                         std::vector<std::shared_ptr<object::Object>>());

                     for (int i = 1; i < len_elems; i++)
                       return_array->elements_.push_back(
                           array_obj->elements_[i]);
                     return return_array;
                   }
                   return evaluator::NULLL;
                 })},
    {"last", std::make_shared<object::BuiltIn>(
                 [](std::vector<std::shared_ptr<object::Object>> input)
                     -> std::shared_ptr<object::Object> {
                   if (input.size() != 1)
                     return evaluator::NewError(
                         "Too many arguments for `last` - can only "
                         "accept one");

                   std::shared_ptr<object::Array> array_obj =
                       std::dynamic_pointer_cast<object::Array>(input[0]);
                   if (!array_obj) {
                     return evaluator::NewError(
                         "argument to `last` must be an array - got %s",
                         input[0]->Type());
                   }

                   int len_elems = array_obj->elements_.size();
                   if (len_elems > 0) {
                     return array_obj->elements_[len_elems - 1];
                   }

                   return evaluator::NULLL;
                 })},
    {"lowercase",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() != 1)
             return evaluator::NewError(
                 "Too many arguments for `lowercase` - can only "
                 "accept one");

           auto string_obj =
               std::dynamic_pointer_cast<object::String>(input[0]);
           if (!string_obj) {
             return evaluator::NewError(
                 "argument to `lowercase` must be a string - got %s",
                 input[0]->Type());
           }

           std::string lcstring = string_obj->value_;
           std::transform(lcstring.begin(), lcstring.end(), lcstring.begin(),
                          [](unsigned char c) { return std::tolower(c); });

           return std::make_shared<object::String>(lcstring);
         })},
    {"uppercase",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() != 1)
             return evaluator::NewError(
                 "Too many arguments for `uppercase` - can only "
                 "accept one");

           auto string_obj =
               std::dynamic_pointer_cast<object::String>(input[0]);
           if (!string_obj) {
             return evaluator::NewError(
                 "argument to `uppercase` must be a string - got %s",
                 input[0]->Type());
           }

           std::string ucstring = string_obj->value_;
           std::transform(ucstring.begin(), ucstring.end(), ucstring.begin(),
                          [](unsigned char c) { return std::toupper(c); });

           return std::make_shared<object::String>(ucstring);
         })},
    {"max",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() != 2)
             return evaluator::NewError("Need 2 args for 'max' function");

           auto first_num = std::dynamic_pointer_cast<object::Number>(input[0]);
           auto second_num =
               std::dynamic_pointer_cast<object::Number>(input[1]);
           if (!first_num || !second_num) {
             return evaluator::NewError(
                 "argument to `max` must be two numbers.");
           }
           return std::make_shared<object::Number>(
               std::max(first_num->value_, second_num->value_));
         })},
    {"min",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() != 2)
             return evaluator::NewError("Need 2 args for 'min' function");

           auto first_num = std::dynamic_pointer_cast<object::Number>(input[0]);
           auto second_num =
               std::dynamic_pointer_cast<object::Number>(input[1]);
           if (!first_num || !second_num) {
             return evaluator::NewError(
                 "argument to `min` must be two numbers.");
           }
           return std::make_shared<object::Number>(
               std::min(first_num->value_, second_num->value_));
         })},
    {"midi_ref",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           (void)args;
           repl_queue.push(build_midi_ref());
           return evaluator::NULLL;
         })},
    {"print_keys",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int scale_type = 0;
           if (!args.empty()) {
             auto num = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (num) scale_type = num->value_;
           }
           repl_queue.push(build_keys_ref(scale_type));
           return evaluator::NULLL;
         })},
    {"now", std::make_shared<object::BuiltIn>(
                [](const std::vector<std::shared_ptr<object::Object>>& args)
                    -> std::shared_ptr<object::Object> {
                  auto action =
                      std::make_unique<AudioActionItem>(AudioAction::NOW);
                  audio_queue.push(std::move(action));
                  int val = -1;
                  auto current_tick = audio_reply_queue.pop();
                  if (current_tick) val = current_tick.value();
                  return std::make_shared<object::Number>(val);
                })},
    {"algoz", std::make_shared<object::BuiltIn>(
                  [](const std::vector<std::shared_ptr<object::Object>>& args)
                      -> std::shared_ptr<object::Object> {
                    (void)args;
                    global_mixr->PrintDxAlgos();
                    return evaluator::NULLL;
                  })},
    {"ratioz", std::make_shared<object::BuiltIn>(
                   [](const std::vector<std::shared_ptr<object::Object>>& args)
                       -> std::shared_ptr<object::Object> {
                     (void)args;
                     auto ratios = std::make_shared<object::Array>(
                         std::vector<std::shared_ptr<object::Object>>());
                     for (double r : SBAudio::GetDxRatios()) {
                       ratios->elements_.push_back(
                           std::make_shared<object::Number>(r));
                     }
                     return ratios;
                   })},
    {"push", std::make_shared<object::BuiltIn>(
                 [](std::vector<std::shared_ptr<object::Object>> input)
                     -> std::shared_ptr<object::Object> {
                   if (input.size() != 2)
                     return evaluator::NewError(
                         "`push` requires two arguments - array and "
                         "object");

                   std::shared_ptr<object::Array> array_obj =
                       std::dynamic_pointer_cast<object::Array>(input[0]);
                   if (!array_obj) {
                     return evaluator::NewError(
                         "argument to `push` must be an array - got %s",
                         input[0]->Type());
                   }

                   // auto return_array = std::make_shared<object::Array>(
                   //    std::vector<std::shared_ptr<object::Object>>());

                   // int len_elems = array_obj->elements_.size();
                   // for (int i = 0; i < len_elems; i++)
                   //    return_array->elements_.push_back(
                   //        array_obj->elements_[i]);

                   array_obj->elements_.push_back(input[1]);

                   return array_obj;
                 })},
    // log(...) - like print, but shows the text at the end of the status bar
    // instead of scrolling. log() with no args clears it.
    {"log", std::make_shared<object::BuiltIn>(
                [](const std::vector<std::shared_ptr<object::Object>>& args)
                    -> std::shared_ptr<object::Object> {
                  std::stringstream out;
                  for (auto& o : args) out << o->Inspect();
                  global_mixr->SetStatusLog(out.str());
                  return evaluator::NULLL;
                })},
    {"print", std::make_shared<object::BuiltIn>(
                  [](const std::vector<std::shared_ptr<object::Object>>& args)
                      -> std::shared_ptr<object::Object> {
                    std::stringstream out;
                    for (auto& o : args) {
                      out << o->Inspect();
                    }

                    std::cout << out.str() << std::endl;

                    return evaluator::NULLL;
                  })},
    {"draw_bar",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.empty()) return evaluator::NULLL;

           auto val_obj = std::dynamic_pointer_cast<object::Number>(args[0]);
           if (!val_obj) return evaluator::NULLL;

           double val = val_obj->value_;
           int width = 40;
           std::string label = "";
           int at_tick = -1;
           int row = -1;

           for (int i = 1; i < (int)args.size(); i++) {
             auto at_obj = std::dynamic_pointer_cast<object::At>(args[i]);
             if (at_obj) {
               at_tick = (int)at_obj->value_;
               continue;
             }
             auto row_obj = std::dynamic_pointer_cast<object::Row>(args[i]);
             if (row_obj) {
               row = (int)row_obj->value_;
               continue;
             }
             auto w = std::dynamic_pointer_cast<object::Number>(args[i]);
             if (w && width == 40) {
               width = (int)w->value_;
               continue;
             }
             auto l = std::dynamic_pointer_cast<object::String>(args[i]);
             if (l) label = l->value_;
           }

           if (at_tick >= 0) {
             ScheduledDisplayItem item;
             // run() may be called with MIDI lookahead (up to PPBAR/2 before
             // bar start). Snap to the nearest bar boundary so items fire at
             // the correct bar-relative time regardless of lookahead offset.
             int cur = global_mixr->midi_tick_.load();
             int tick_in_bar = cur % PPBAR;
             int bar_start = (tick_in_bar <= PPBAR / 2)
                                 ? (cur - tick_in_bar)
                                 : (cur - tick_in_bar + PPBAR);
             item.target_tick = bar_start + at_tick;
             item.val = val;
             item.width = width;
             item.label = label;
             item.row = row;
             item.type = DisplayType::BAR;
             display_queue.push(std::move(item));
             return evaluator::NULLL;
           }

           if (val < 0.0) val = 0.0;
           if (val > 1.0) val = 1.0;
           int filled = (int)(val * width);
           const char* color = val < 0.5   ? COOL_COLOR_GREEN
                               : val < 0.8 ? COOL_COLOR_YELLOW
                                           : ANSI_COLOR_RED;
           std::stringstream ss;
           if (row >= 0) ss << "\0337\033[" << (row + 1) << "A";
           if (!label.empty()) ss << label << " ";
           ss << "[" << color;
           for (int i = 0; i < width; i++) ss << (i < filled ? "█" : " ");
           char buf[16];
           snprintf(buf, sizeof(buf), "%.3f", val);
           ss << ANSI_COLOR_RESET << "] " << color << buf << ANSI_COLOR_RESET;
           if (row >= 0)
             ss << "\0338";
           else
             ss << "\r";
           std::cout << ss.str() << std::flush;

           return evaluator::NULLL;
         })},
    {"draw_plot",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.empty()) return evaluator::NULLL;
           auto val_obj = std::dynamic_pointer_cast<object::Number>(args[0]);
           if (!val_obj) return evaluator::NULLL;

           double val = val_obj->value_;
           int width = 40;
           std::string label = "";
           int at_tick = -1;
           int row = -1;

           for (int i = 1; i < (int)args.size(); i++) {
             auto at_obj = std::dynamic_pointer_cast<object::At>(args[i]);
             if (at_obj) {
               at_tick = (int)at_obj->value_;
               continue;
             }
             auto row_obj = std::dynamic_pointer_cast<object::Row>(args[i]);
             if (row_obj) {
               row = (int)row_obj->value_;
               continue;
             }
             auto w = std::dynamic_pointer_cast<object::Number>(args[i]);
             if (w && width == 40) {
               width = (int)w->value_;
               continue;
             }
             auto l = std::dynamic_pointer_cast<object::String>(args[i]);
             if (l) label = l->value_;
           }

           if (at_tick >= 0) {
             ScheduledDisplayItem item;
             int cur = global_mixr->midi_tick_.load();
             int tick_in_bar = cur % PPBAR;
             int bar_start = (tick_in_bar <= PPBAR / 2)
                                 ? (cur - tick_in_bar)
                                 : (cur - tick_in_bar + PPBAR);
             item.target_tick = bar_start + at_tick;
             item.val = val;
             item.width = width;
             item.label = label;
             item.row = row;
             item.bar_pos = at_tick;
             item.type = DisplayType::PLOT;
             display_queue.push(std::move(item));
             return evaluator::NULLL;
           }

           static std::unordered_map<std::string, std::deque<double>> plot_bufs;
           auto& buf = plot_bufs[label];
           buf.push_back(val);
           while ((int)buf.size() > width) buf.pop_front();

           static const char* sparks[] = {" ", "▁", "▂", "▃", "▄",
                                          "▅", "▆", "▇", "█"};
           std::stringstream ss;
           if (row > 0) ss << "\033[s\033[" << row << ";1H";
           if (!label.empty()) ss << label << " ";
           ss << COOL_COLOR_GREEN << "[";
           for (double v : buf)
             ss << sparks[(int)(std::min(std::max(v, 0.0), 1.0) * 8)];
           ss << "]" << ANSI_COLOR_RESET << "\033[K";
           if (row > 0)
             ss << "\033[u";
           else
             ss << "\r";
           std::cout << ss.str() << std::flush;

           return evaluator::NULLL;
         })},
    // draw_array(arr, height=1, "label", at=, row=)
    // Draws an array of 0.0-1.0 values (e.g. spectrum(gen, 16)) as a bar chart,
    // one cell per element. height=1 is a single-line sparkline.
    {"draw_array",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           return QueueChartDisplay(args, DisplayType::ARRAY, "draw_array");
         })},
    {"draw_graph",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           return QueueChartDisplay(args, DisplayType::GRAPH, "draw_graph");
         })},
    {"freqview",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           // freqview() whole mix, freqview(gen) one generator,
           // freqview(false) / freqview("off") closes. The REPL thread
           // draws it full screen until Esc / q.
           if (args.size() > 1)
             return evaluator::NewError(
                 "freqview takes 0 or 1 args: a sound generator, or false "
                 "to close");
           if (args.empty()) {
             freqview::Open(Mixer::kMixSource, "mix");
             return evaluator::NULLL;
           }
           if (auto sg =
                   std::dynamic_pointer_cast<object::SoundGenerator>(args[0])) {
             std::string name = "sg" + std::to_string(sg->soundgen_id_);
             if (global_env) {
               auto by_id = global_env->GetSoundGeneratorsById();
               auto it = by_id.find(sg->soundgen_id_);
               if (it != by_id.end()) name = it->second;
             }
             freqview::Open(sg->soundgen_id_, name);
             return evaluator::NULLL;
           }
           if (auto str = std::dynamic_pointer_cast<object::String>(args[0])) {
             if (str->value_ == "off") {
               freqview::Close();
               return evaluator::NULLL;
             }
             return evaluator::NewError(
                 "freqview: unknown option \"%s\" (use \"off\")",
                 str->value_.c_str());
           }
           if (args[0]->Type() == object::BOOLEAN_OBJ) {
             if (evaluator::ObjectToNativeBool(args[0]))
               freqview::Open(Mixer::kMixSource, "mix");
             else
               freqview::Close();
             return evaluator::NULLL;
           }
           return evaluator::NewError(
               "freqview: arg must be a sound generator, or false to close");
         })},
    {"funcz", std::make_shared<object::BuiltIn>(
                  [](const std::vector<std::shared_ptr<object::Object>>& args)
                      -> std::shared_ptr<object::Object> {
                    (void)args;
                    global_mixr->PrintFuncAndGenInfo();
                    return evaluator::NULLL;
                  })},
    {"timing_info",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           (void)args;
           global_mixr->PrintTimingInfo();
           return evaluator::NULLL;
         })},
    {"reverse",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() != 1)
             return evaluator::NewError(
                 "`reverse` requires a single array or string "
                 "argument.");

           std::shared_ptr<object::Array> array_obj =
               std::dynamic_pointer_cast<object::Array>(input[0]);
           if (array_obj) {
             auto return_array =
                 std::make_shared<object::Array>(array_obj->elements_);

             std::reverse(return_array->elements_.begin(),
                          return_array->elements_.end());
             return return_array;
           }

           auto midi_array =
               std::dynamic_pointer_cast<object::MidiArray>(input[0]);
           if (midi_array) {
             auto return_array =
                 std::make_shared<object::MidiArray>(midi_array->notes_on_);

             for (auto& e : return_array->notes_on_) {
               e.playback_tick = PPBAR - e.playback_tick;
             }

             return return_array;
           }

           std::shared_ptr<object::String> string_obj =
               std::dynamic_pointer_cast<object::String>(input[0]);
           if (string_obj) {
             std::string reversed_string = string_obj->value_;
             reverse(reversed_string.begin(), reversed_string.end());
             return std::make_shared<object::String>(reversed_string);
           }

           return evaluator::NULLL;
         })},
    {"rotate",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() != 2)
             return evaluator::NewError(
                 "`rotate` requires two args - an array or "
                 "string plus a num of positions to rotate.");

           auto number = std::dynamic_pointer_cast<object::Number>(input[1]);

           auto pat_obj = std::dynamic_pointer_cast<object::Pattern>(input[0]);
           if (pat_obj && number) {
             auto evaluated_pat = pat_obj->Eval();
             auto return_array = ExtractArrayFromPattern(evaluated_pat);

             auto rotate_by =
                 (int)number->value_ % return_array->elements_.size();

             if (return_array->elements_.size() == 3840 && rotate_by < 16) {
               rotate_by *= 240;
             }

             std::rotate(return_array->elements_.begin(),
                         return_array->elements_.begin() + rotate_by,
                         return_array->elements_.end());

             return return_array;
           }

           std::shared_ptr<object::Array> array_obj =
               std::dynamic_pointer_cast<object::Array>(input[0]);
           if (array_obj && number) {
             auto return_array =
                 std::make_shared<object::Array>(array_obj->elements_);

             auto rotate_by =
                 (int)number->value_ % return_array->elements_.size();

             if (array_obj->elements_.size() == 3840 && rotate_by < 16) {
               rotate_by *= 240;
             }

             std::rotate(return_array->elements_.begin(),
                         return_array->elements_.begin() + rotate_by,
                         return_array->elements_.end());

             return return_array;
           }

           auto midi_array =
               std::dynamic_pointer_cast<object::MidiArray>(input[0]);
           if (midi_array && number) {
             auto return_array =
                 std::make_shared<object::MidiArray>(midi_array->notes_on_);

             auto rotate_by = number->value_ * 240;

             std::cout << "ROTATING MIDI ARRAY BY " << number->value_ << " ("
                       << rotate_by << ")" << std::endl;

             for (auto& e : return_array->notes_on_) {
               e.playback_tick = (int)(e.playback_tick + rotate_by) % PPBAR;
             }

             return return_array;
           }

           std::shared_ptr<object::String> string_obj =
               std::dynamic_pointer_cast<object::String>(input[0]);
           if (string_obj && number) {
             std::string rotated_string = string_obj->value_;
             std::rotate(rotated_string.begin(),
                         rotated_string.begin() + number->value_,
                         rotated_string.end());
             return std::make_shared<object::String>(rotated_string);
           }

           return evaluator::NULLL;
         })},
    {"send",
     std::make_shared<
         object::BuiltIn>([](std::vector<std::shared_ptr<object::Object>> input)
                              -> std::shared_ptr<object::Object> {
       if (input.size() < 2)
         return evaluator::NewError(
             "`send` requires at least two args - destination fx and sources");

       auto at_obj = std::find_if(input.begin(), input.end(),
                                  [](std::shared_ptr<object::Object> o) {
                                    return o->Type() == object::AT_OBJ;
                                  });
       int delayed_by{0};
       if (at_obj != input.end()) {
         auto at = std::dynamic_pointer_cast<object::At>(*at_obj);
         if (at) {
           delayed_by = at->value_;
         }
       }

       int destination_fx = -1;
       auto fx_number_obj = std::dynamic_pointer_cast<object::Number>(input[0]);
       if (fx_number_obj) {
         destination_fx = fx_number_obj->value_;
       } else {
         auto fx_string_obj =
             std::dynamic_pointer_cast<object::String>(input[0]);
         if (fx_string_obj) {
           std::string dest = fx_string_obj->value_;
           if (dest == "delay")
             destination_fx = 0;
           else if (dest == "reverb")
             destination_fx = 1;
           else if (dest == "distort")
             destination_fx = 2;
         }
       }
       if (destination_fx < 0 || destination_fx > 2) {
         std::cerr << "FX NUM:" << destination_fx
                   << " isnae valid - whit's going on?" << std::endl;
         return evaluator::NULLL;
       }

       auto action =
           std::make_unique<AudioActionItem>(AudioAction::MIXER_FX_UPDATE);
       action->mixer_fx_id = destination_fx;
       action->delayed_by = delayed_by;

       auto sg_array = std::dynamic_pointer_cast<object::Array>(input[1]);
       if (sg_array) {
         for (auto const& e : sg_array->elements_) {
           auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(e);
           if (sg) {
             action->group_of_soundgens.push_back(sg->soundgen_id_);
           }
         }
       } else {
         auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(input[1]);
         if (sg) {
           action->group_of_soundgens.push_back(sg->soundgen_id_);
         }
       }
       if (action->group_of_soundgens.size() == 0) {
         std::cout << "NO SOUNDGENS FOUND, RETURNING..\n";
         return evaluator::NULLL;
       }

       double intensity_val = 0.4;
       if (input.size() == 3) {
         auto intensity_obj =
             std::dynamic_pointer_cast<object::Number>(input[2]);
         if (intensity_obj) {
           intensity_val = intensity_obj->value_;
         }
       }
       action->fx_intensity = intensity_val;
       audio_queue.push(std::move(action));
       return evaluator::NULLL;
     })},
    {"set_send",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() != 3)
             return evaluator::NewError(
                 "set_send requires 3 args: gen, fx "
                 "(\"delay\"/\"reverb\"/\"distort\"), level");
           auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (!sg) return evaluator::NULLL;
           int fx_id = -1;
           if (auto num = std::dynamic_pointer_cast<object::Number>(args[1]))
             fx_id = static_cast<int>(num->value_);
           else if (auto str =
                        std::dynamic_pointer_cast<object::String>(args[1])) {
             if (str->value_ == "delay" || str->value_ == "dly")
               fx_id = 0;
             else if (str->value_ == "reverb" || str->value_ == "rev")
               fx_id = 1;
             else if (str->value_ == "distort" || str->value_ == "dst")
               fx_id = 2;
           }
           if (fx_id < 0 || fx_id > 2)
             return evaluator::NewError(
                 "set_send: fx must be delay/reverb/distort (or 0/1/2)");
           auto lvl = std::dynamic_pointer_cast<object::Number>(args[2]);
           if (!lvl) return evaluator::NULLL;
           auto action =
               std::make_unique<AudioActionItem>(AudioAction::MIXER_FX_UPDATE);
           action->mixer_fx_id = fx_id;
           action->delayed_by = 0;
           action->group_of_soundgens.push_back(sg->soundgen_id_);
           action->fx_intensity = lvl->value_;
           audio_queue.push(std::move(action));
           return evaluator::NULLL;
         })},
    {"unsend",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.empty())
             return evaluator::NewError(
                 "`unsend` requires fx name (delay/reverb/distort) and "
                 "optionally a generator");
           int fx_id = -1;
           if (auto str = std::dynamic_pointer_cast<object::String>(input[0])) {
             if (str->value_ == "delay" || str->value_ == "dly")
               fx_id = 0;
             else if (str->value_ == "reverb" || str->value_ == "rev")
               fx_id = 1;
             else if (str->value_ == "distort" || str->value_ == "dst")
               fx_id = 2;
           } else if (auto num =
                          std::dynamic_pointer_cast<object::Number>(input[0])) {
             fx_id = static_cast<int>(num->value_);
           }
           if (fx_id < 0 || fx_id > 2)
             return evaluator::NewError(
                 "unsend: fx must be delay/reverb/distort (or 0/1/2)");

           auto action =
               std::make_unique<AudioActionItem>(AudioAction::MIXER_FX_UPDATE);
           action->mixer_fx_id = fx_id;
           action->fx_intensity = 0.0;
           action->delayed_by = 0;

           if (input.size() >= 2) {
             // unsend specific generator(s)
             auto sg =
                 std::dynamic_pointer_cast<object::SoundGenerator>(input[1]);
             if (sg) {
               action->group_of_soundgens.push_back(sg->soundgen_id_);
             } else {
               auto arr = std::dynamic_pointer_cast<object::Array>(input[1]);
               if (arr) {
                 for (auto const& e : arr->elements_) {
                   auto asg =
                       std::dynamic_pointer_cast<object::SoundGenerator>(e);
                   if (asg)
                     action->group_of_soundgens.push_back(asg->soundgen_id_);
                 }
               }
             }
           } else {
             // unsend all — sentinel -1
             action->group_of_soundgens.push_back(-1);
           }

           audio_queue.push(std::move(action));
           return evaluator::NULLL;
         })},
    {"xassign",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() < 2)
             return evaluator::NewError(
                 "`xassign` requires at least two args - channel 0(L) or 1(R) "
                 "and source");

           auto at_obj = std::find_if(input.begin(), input.end(),
                                      [](std::shared_ptr<object::Object> o) {
                                        return o->Type() == object::AT_OBJ;
                                      });
           int delayed_by{0};
           if (at_obj != input.end()) {
             auto at = std::dynamic_pointer_cast<object::At>(*at_obj);
             if (at) {
               delayed_by = at->value_;
             }
           }

           auto xfade_left_or_right =
               std::dynamic_pointer_cast<object::Number>(input[0]);
           if (xfade_left_or_right) {
             auto action = std::make_unique<AudioActionItem>(
                 AudioAction::MIXER_XFADE_ASSIGN);
             action->delayed_by = delayed_by;
             action->xfade_channel =
                 static_cast<unsigned int>(xfade_left_or_right->value_);

             auto sg_array = std::dynamic_pointer_cast<object::Array>(input[1]);
             if (sg_array) {
               for (auto const& e : sg_array->elements_) {
                 auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(e);
                 if (sg) {
                   action->group_of_soundgens.push_back(sg->soundgen_id_);
                 }
               }
             } else {
               auto sg =
                   std::dynamic_pointer_cast<object::SoundGenerator>(input[1]);
               if (sg) {
                 action->group_of_soundgens.push_back(sg->soundgen_id_);
               }
             }
             if (action->group_of_soundgens.size() == 0) {
               std::cout << "NO SOUNDGENS FOUND, RETURNING..\n";
               return evaluator::NULLL;
             }
             audio_queue.push(std::move(action));
           }
           return evaluator::NULLL;
         })},
    {"xclear", std::make_shared<object::BuiltIn>(
                   [](std::vector<std::shared_ptr<object::Object>> input)
                       -> std::shared_ptr<object::Object> {
                     auto at_obj =
                         std::find_if(input.begin(), input.end(),
                                      [](std::shared_ptr<object::Object> o) {
                                        return o->Type() == object::AT_OBJ;
                                      });
                     int delayed_by{0};
                     if (at_obj != input.end()) {
                       auto at = std::dynamic_pointer_cast<object::At>(*at_obj);
                       if (at) {
                         delayed_by = at->value_;
                       }
                     }

                     auto action = std::make_unique<AudioActionItem>(
                         AudioAction::MIXER_XFADE_CLEAR);
                     action->delayed_by = delayed_by;

                     audio_queue.push(std::move(action));
                     return evaluator::NULLL;
                   })},
    {"xremove",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() < 2)
             return evaluator::NewError(
                 "`xremove` requires at least two args - channel 0(L) or 1(R) "
                 "and source");

           auto at_obj = std::find_if(input.begin(), input.end(),
                                      [](std::shared_ptr<object::Object> o) {
                                        return o->Type() == object::AT_OBJ;
                                      });
           int delayed_by{0};
           if (at_obj != input.end()) {
             auto at = std::dynamic_pointer_cast<object::At>(*at_obj);
             if (at) {
               delayed_by = at->value_;
             }
           }

           auto xfade_left_or_right =
               std::dynamic_pointer_cast<object::Number>(input[0]);
           if (xfade_left_or_right) {
             auto action = std::make_unique<AudioActionItem>(
                 AudioAction::MIXER_XFADE_REMOVE);
             action->delayed_by = delayed_by;
             action->xfade_channel =
                 static_cast<unsigned int>(xfade_left_or_right->value_);

             auto sg_array = std::dynamic_pointer_cast<object::Array>(input[1]);
             if (sg_array) {
               for (auto const& e : sg_array->elements_) {
                 auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(e);
                 if (sg) {
                   action->group_of_soundgens.push_back(sg->soundgen_id_);
                 }
               }
             } else {
               auto sg =
                   std::dynamic_pointer_cast<object::SoundGenerator>(input[1]);
               if (sg) {
                 action->group_of_soundgens.push_back(sg->soundgen_id_);
               }
             }
             if (action->group_of_soundgens.size() == 0) {
               std::cout << "NO SOUNDGENS FOUND, RETURNING..\n";
               return evaluator::NULLL;
             }
             audio_queue.push(std::move(action));
           }
           return evaluator::NULLL;
         })},
    {"xfade",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() == 0)
             return evaluator::NewError(
                 "`xfade` requires at least one arg - a direction LEFT(0) or "
                 "RIGHT(1)");

           auto at_obj = std::find_if(input.begin(), input.end(),
                                      [](std::shared_ptr<object::Object> o) {
                                        return o->Type() == object::AT_OBJ;
                                      });
           int delayed_by{0};
           if (at_obj != input.end()) {
             auto at = std::dynamic_pointer_cast<object::At>(*at_obj);
             if (at) {
               delayed_by = at->value_;
             }
           }

           auto num_obj = std::dynamic_pointer_cast<object::Number>(input[0]);
           if (num_obj) {
             auto action = std::make_unique<AudioActionItem>(
                 AudioAction::MIXER_XFADE_ACTION);
             action->delayed_by = delayed_by;
             action->xfade_direction =
                 static_cast<unsigned int>(num_obj->value_);
             audio_queue.push(std::move(action));
           }
           return evaluator::NULLL;
         })},
    {"is_array", std::make_shared<object::BuiltIn>(
                     [](std::vector<std::shared_ptr<object::Object>> input)
                         -> std::shared_ptr<object::Object> {
                       if (input.size() != 1)
                         return evaluator::NewError(
                             "`is_array` requires a single arg - an array");

                       std::shared_ptr<object::Array> array_obj =
                           std::dynamic_pointer_cast<object::Array>(input[0]);
                       if (array_obj) {
                         return evaluator::NativeBoolToBooleanObject(true);
                       }
                       return evaluator::NativeBoolToBooleanObject(false);
                     })},
    {"invert",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> input)
             -> std::shared_ptr<object::Object> {
           if (input.size() != 1)
             return evaluator::NewError(
                 "`invert` requires a single args - an array");

           std::shared_ptr<object::Array> array_obj =
               std::dynamic_pointer_cast<object::Array>(input[0]);
           if (array_obj) {
             auto return_array = std::make_shared<object::Array>(
                 std::vector<std::shared_ptr<object::Object>>());

             for (auto e : array_obj->elements_) {
               std::shared_ptr<object::Number> num_obj =
                   std::dynamic_pointer_cast<object::Number>(e);
               if (num_obj) {
                 auto new_num_obj =
                     std::make_shared<object::Number>(!num_obj->value_);
                 return_array->elements_.push_back(new_num_obj);
               } else if (e->Type() == "NULL") {
                 auto new_num_obj = std::make_shared<object::Number>(1);
                 return_array->elements_.push_back(new_num_obj);
               } else if (e->Type() == "ARRAY") {
                 std::shared_ptr<object::Array> inner_array_obj =
                     std::dynamic_pointer_cast<object::Array>(e);
                 if (inner_array_obj) {
                   if (inner_array_obj->elements_.size() > 0) {
                     auto new_num_obj = std::make_shared<object::Number>(1);
                     return_array->elements_.push_back(new_num_obj);
                   } else {
                     auto new_num_obj = std::make_shared<object::Number>(0);
                     return_array->elements_.push_back(new_num_obj);
                   }
                 } else {
                   auto new_num_obj = std::make_shared<object::Number>(0);
                   return_array->elements_.push_back(new_num_obj);
                 }
               } else {
                 auto new_num_obj = std::make_shared<object::Number>(0);
                 return_array->elements_.push_back(new_num_obj);
               }
             }

             return return_array;
           }
           auto pattern_obj =
               std::dynamic_pointer_cast<object::Pattern>(input[0]);
           if (pattern_obj) {
             auto evaluated_pat = pattern_obj->Print();
             auto intz = ExtractIntsFromEvalPattern(evaluated_pat);
             auto stepseq = ShrinkPatternToStepSequence(intz);

             auto return_array = std::make_shared<object::Array>(
                 std::vector<std::shared_ptr<object::Object>>());

             for (int i = 0; i < (int)stepseq.size(); ++i) {
               auto new_num_obj = std::make_shared<object::Number>(!stepseq[i]);
               return_array->elements_.push_back(new_num_obj);
             }
             return return_array;
           }

           return evaluator::NULLL;
         })},
    {"spectrum",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.empty() || args.size() > 2)
             return evaluator::NewError(
                 "spectrum requires 1 or 2 args: gen, bands (8, 16 or 32)");
           auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (!sg)
             return evaluator::NewError(
                 "spectrum: first arg must be a sound generator");
           int num_bands = 16;
           if (args.size() == 2) {
             auto num = std::dynamic_pointer_cast<object::Number>(args[1]);
             if (!num)
               return evaluator::NewError(
                   "spectrum: bands must be a number (8, 16 or 32)");
             num_bands = static_cast<int>(num->value_);
           }
           if (num_bands != 8 && num_bands != 16 && num_bands != 32)
             return evaluator::NewError("spectrum: bands must be 8, 16 or 32");

           // Waits up to one audio buffer for the audio thread to snapshot
           // the generator's output (fine from the repl or a computation).
           auto bands = global_mixr->SpectrumBands(sg->soundgen_id_, num_bands);
           global_mixr->BroadcastSpectrum(sg->soundgen_id_, bands);

           auto result = std::make_shared<object::Array>(
               std::vector<std::shared_ptr<object::Object>>());
           for (double v : bands)
             result->elements_.push_back(std::make_shared<object::Number>(v));
           return result;
         })},
    {"solo",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           // Find optional @ delay
           int delayed_by{0};
           for (auto& a : args) {
             if (a->Type() == object::AT_OBJ) {
               auto at = std::dynamic_pointer_cast<object::At>(a);
               if (at) delayed_by = at->value_;
               break;
             }
           }

           // Find optional dur=N (bars) — DURATION_OBJ from "dur=N" syntax
           int unsolo_after_ticks{-1};
           for (auto& a : args) {
             if (a->Type() == object::DURATION_OBJ) {
               auto dur = std::dynamic_pointer_cast<object::Duration>(a);
               if (dur && dur->value_ > 0)
                 unsolo_after_ticks = static_cast<int>(dur->value_);
               break;
             }
           }

           // Schedule UNSOLO: after explicit duration, or at next loop start.
           // We read the current absolute midi tick so the "next bar" calc
           // accounts for where we actually are in the bar right now.
           {
             auto unsolo =
                 std::make_unique<AudioActionItem>(AudioAction::UNSOLO);
             if (unsolo_after_ticks >= 0) {
               unsolo->delayed_by = delayed_by + unsolo_after_ticks;
             } else {
               // Compute ticks from the solo-start position to the next bar
               // boundary.  Never returns 0 so delayed_by is always > 0.
               int cur = global_mixr->midi_tick_.load();
               int pos_at_solo_start = (cur + delayed_by) % PPBAR;
               int ticks_to_bar = (pos_at_solo_start == 0)
                                      ? PPBAR
                                      : (PPBAR - pos_at_solo_start);
               unsolo->delayed_by = delayed_by + ticks_to_bar;
             }
             audio_queue.push(std::move(unsolo));
           }

           // Helper: push a SOLO action for one soundgen id
           auto solo_one = [&](int id) {
             auto action = std::make_unique<AudioActionItem>(AudioAction::SOLO);
             action->soundgen_num = id;
             action->delayed_by = delayed_by;
             audio_queue.push(std::move(action));
           };

           // Accept individual SoundGenerators and/or arrays of them
           for (auto& a : args) {
             auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(a);
             if (sg) {
               solo_one(sg->soundgen_id_);
               continue;
             }
             auto arr = std::dynamic_pointer_cast<object::Array>(a);
             if (arr) {
               for (auto& elem : arr->elements_) {
                 auto esg =
                     std::dynamic_pointer_cast<object::SoundGenerator>(elem);
                 if (esg) solo_one(esg->soundgen_id_);
               }
             }
           }
           return evaluator::NULLL;
         })},
    {"unsolo", std::make_shared<object::BuiltIn>(
                   [](const std::vector<std::shared_ptr<object::Object>>& args)
                       -> std::shared_ptr<object::Object> {
                     auto at_obj =
                         std::find_if(args.begin(), args.end(),
                                      [](std::shared_ptr<object::Object> o) {
                                        return o->Type() == object::AT_OBJ;
                                      });
                     int delayed_by{0};
                     if (at_obj != args.end()) {
                       auto at = std::dynamic_pointer_cast<object::At>(*at_obj);
                       if (at) delayed_by = at->value_;
                     }
                     auto action =
                         std::make_unique<AudioActionItem>(AudioAction::UNSOLO);
                     action->delayed_by = delayed_by;
                     audio_queue.push(std::move(action));
                     return evaluator::NULLL;
                   })},
    {"mvol", std::make_shared<object::BuiltIn>(
                 [](const std::vector<std::shared_ptr<object::Object>>& args)
                     -> std::shared_ptr<object::Object> {
                   if (args.size() != 1)
                     return evaluator::NewError(
                         "`Master Volume` requires a volume value.");

                   auto num_obj =
                       std::dynamic_pointer_cast<object::Number>(args[0]);
                   if (!num_obj) return evaluator::NULLL;

                   auto action =
                       std::make_unique<AudioActionItem>(AudioAction::VOLUME);
                   action->new_volume = num_obj->value_;
                   audio_queue.push(std::move(action));
                   return evaluator::NULLL;
                 })},
    {"global_reverb",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 1) {
             auto num = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (num) {
               auto action =
                   std::make_unique<AudioActionItem>(AudioAction::MIXER_UPDATE);
               action->mixer_fx_id = -1;
               action->is_xfader = false;
               action->param_name = "global_reverb";
               action->param_val = std::to_string(num->value_);
               audio_queue.push(std::move(action));
             }
           }
           return evaluator::NULLL;
         })},
    {"global_delay",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 1) {
             auto num = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (num) {
               auto action =
                   std::make_unique<AudioActionItem>(AudioAction::MIXER_UPDATE);
               action->mixer_fx_id = -1;
               action->is_xfader = false;
               action->param_name = "global_delay";
               action->param_val = std::to_string(num->value_);
               audio_queue.push(std::move(action));
             }
           }
           return evaluator::NULLL;
         })},
    {"global_reverb_fb",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 1) {
             auto num = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (num) {
               auto action =
                   std::make_unique<AudioActionItem>(AudioAction::MIXER_UPDATE);
               action->mixer_fx_id = -1;
               action->is_xfader = false;
               action->param_name = "global_reverb_fb";
               action->param_val = std::to_string(num->value_);
               audio_queue.push(std::move(action));
             }
           }
           return evaluator::NULLL;
         })},
    {"global_delay_fb",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 1) {
             auto num = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (num) {
               auto action =
                   std::make_unique<AudioActionItem>(AudioAction::MIXER_UPDATE);
               action->mixer_fx_id = -1;
               action->is_xfader = false;
               action->param_name = "global_delay_fb";
               action->param_val = std::to_string(num->value_);
               audio_queue.push(std::move(action));
             }
           }
           return evaluator::NULLL;
         })},
    {"global_eq",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 1) {
             auto num = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (num) {
               auto action =
                   std::make_unique<AudioActionItem>(AudioAction::MIXER_UPDATE);
               action->mixer_fx_id = -1;
               action->is_xfader = false;
               action->param_name = "global_eq";
               action->param_val = std::to_string(num->value_);
               audio_queue.push(std::move(action));
             }
           }
           return evaluator::NULLL;
         })},
    {"global_eq_fb",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 1) {
             auto num = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (num) {
               auto action =
                   std::make_unique<AudioActionItem>(AudioAction::MIXER_UPDATE);
               action->mixer_fx_id = -1;
               action->is_xfader = false;
               action->param_name = "global_eq_fb";
               action->param_val = std::to_string(num->value_);
               audio_queue.push(std::move(action));
             }
           }
           return evaluator::NULLL;
         })},
    {"stop",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() != 1)
             return evaluator::NewError(
                 "`stop` requires a sound_generator target");

           auto soundgen =
               std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (soundgen) {
             auto action = std::make_unique<AudioActionItem>(AudioAction::STOP);
             action->soundgen_num = soundgen->soundgen_id_;
             audio_queue.push(std::move(action));
           }
           return evaluator::NULLL;
         })},
    {"note_on",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() < 2)
             return evaluator::NewError(
                 "`note_on` requires at least two "
                 "args - a sound_generator target "
                 "and a midi_note to play.");

           auto soundgen =
               std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (soundgen) {
             int sgid = soundgen->soundgen_id_;
             std::vector<int> midi_nums = GetMidiNotes(args[1]);
             int vel = 128;
             int dur = 240;

             for (auto a : args) {
               if (a->Type() == object::DURATION_OBJ) {
                 auto dur_obj = std::dynamic_pointer_cast<object::Duration>(a);
                 dur = dur_obj->value_;
               } else if (a->Type() == object::VELOCITY_OBJ) {
                 auto vel_obj = std::dynamic_pointer_cast<object::Velocity>(a);
                 vel = vel_obj->value_;
               }
             }

             note_on(sgid, midi_nums, vel, dur);
           }

           return evaluator::NULLL;
         })},
    {"note_on_at",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() < 3)
             return evaluator::NewError(
                 "`note_on_at` requires at least three args - a "
                 "sound_generator target, a midi_note to play and a time "
                 "in the future specified in midi ticks.");

           auto soundgen =
               std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (soundgen) {
             int sgid = soundgen->soundgen_id_;
             std::vector<int> midi_nums = GetMidiNotes(args[1]);

             auto num_obj = std::dynamic_pointer_cast<object::Number>(args[2]);

             if (!num_obj) return evaluator::NULLL;

             int vel = 128;
             int dur = 240;
             int note_start_time = num_obj->value_;

             for (auto a : args) {
               if (a->Type() == object::DURATION_OBJ) {
                 auto dur_obj = std::dynamic_pointer_cast<object::Duration>(a);
                 dur = dur_obj->value_;
               } else if (a->Type() == object::VELOCITY_OBJ) {
                 auto vel_obj = std::dynamic_pointer_cast<object::Velocity>(a);
                 vel = vel_obj->value_;
               }
             }

             note_on_at(sgid, midi_nums, note_start_time, vel, dur);
           }

           return evaluator::NULLL;
         })},
    {"note_off",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 0)
             return evaluator::NewError(
                 "`note_off` requires at least one arg - "
                 "a sound_generator target "
                 "to stop.");

           auto soundgen =
               std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (soundgen) {
             int sgid = soundgen->soundgen_id_;
             std::vector<int> midi_nums;
             if (args.size() > 1) {
               midi_nums = GetMidiNotes(args[1]);
             }
             note_off(sgid, midi_nums);
           }
           return evaluator::NULLL;
         })},
    {"note_off_at",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() < 3)
             return evaluator::NewError(
                 "`note_off_at` requires at least three args - a "
                 "sound_generator target, a midi_note to stop and a time "
                 "in the future specified in midi ticks.");

           auto soundgen =
               std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (soundgen) {
             int sgid = soundgen->soundgen_id_;
             std::vector<int> midi_nums = GetMidiNotes(args[1]);

             auto num_obj = std::dynamic_pointer_cast<object::Number>(args[2]);

             if (!num_obj) return evaluator::NULLL;

             int note_stop_time = num_obj->value_;

             note_off_at(sgid, midi_nums, note_stop_time);
           }
           return evaluator::NULLL;
         })},
    {"set_pitch",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size >= 2) {
             auto soundgen =
                 std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
             if (soundgen) {
               auto number = std::dynamic_pointer_cast<object::Number>(args[1]);
               if (number) {
                 int delayed_by = 0;
                 if (args_size == 3) {
                   auto delayed_time =
                       std::dynamic_pointer_cast<object::Number>(args[2]);
                   if (delayed_time) delayed_by = delayed_time->value_;
                 }
                 auto action =
                     std::make_unique<AudioActionItem>(AudioAction::UPDATE);
                 action->mixer_soundgen_idx = soundgen->soundgen_id_;
                 action->delayed_by = delayed_by;
                 action->fx_id = -1;
                 action->param_name = "pitch";
                 action->param_val = std::to_string(number->value_);
                 audio_queue.push(std::move(action));
               }
             }
           }
           return evaluator::NULLL;
         })},
    {"speed", std::make_shared<object::BuiltIn>(
                  [](const std::vector<std::shared_ptr<object::Object>>& args)
                      -> std::shared_ptr<object::Object> {
                    std::cout << "INBUILT SPEED CALLED!" << std::endl;
                    (void)args;
                    return evaluator::NULLL;
                  })},
    {"add_fx",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size >= 2) {
             auto soundgen =
                 std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
             if (soundgen &&
                 global_mixr->IsValidSoundgenNum(soundgen->soundgen_id_)) {
               auto mutable_args = args;
               auto fx = interpreter_sound_cmds::ParseFXCmd(mutable_args);
               if (fx.size() > 0) {
                 auto action =
                     std::make_unique<AudioActionItem>(AudioAction::ADD_FX);
                 action->soundgen_num = soundgen->soundgen_id_;
                 action->fx = fx;
                 audio_queue.push(std::move(action));
                 audio_reply_queue
                     .pop();  // block until audio thread confirms fx added
               }
             }
           }
           return evaluator::NULLL;
         })},
    {"clear_fx",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> args)
             -> std::shared_ptr<object::Object> {
           // clear_fx() clears every sound generator; clear_fx(a, b, ...)
           // clears just those. Runs on the audio thread, in order with any
           // queued add_fx / set commands, and blocks until done so a
           // following add_fx lands in fx0.
           std::vector<int> targets;
           if (args.empty()) {
             targets.push_back(-1);
           } else {
             for (auto& arg : args) {
               auto soundgen =
                   std::dynamic_pointer_cast<object::SoundGenerator>(arg);
               if (soundgen &&
                   global_mixr->IsValidSoundgenNum(soundgen->soundgen_id_))
                 targets.push_back(soundgen->soundgen_id_);
             }
           }
           for (int sg_num : targets) {
             auto action =
                 std::make_unique<AudioActionItem>(AudioAction::CLEAR_FX);
             action->soundgen_num = sg_num;
             audio_queue.push(std::move(action));
             audio_reply_queue.pop();
           }
           return evaluator::NULLL;
         })},
    {"add_buf",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size >= 2) {
             auto soundgen =
                 std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
             if (soundgen &&
                 global_mixr->IsValidSoundgenNum(soundgen->soundgen_id_)) {
               if (args[1]->Type() == "STRING") {
                 if (auto cloud = std::dynamic_pointer_cast<object::GrainCloud>(
                         args[0])) {
                   if (cloud->num_bufs_ >= SBAudio::GrainCloud::kMaxSources)
                     return evaluator::NewError(
                         "add_buf: a cloud holds at most %d samples",
                         SBAudio::GrainCloud::kMaxSources);
                   cloud->num_bufs_++;
                 }
                 auto fb =
                     std::make_unique<SBAudio::FileBuffer>(args[1]->Inspect());
                 // Clouds tune each sample to its pitch: guess it here, off
                 // the audio thread.
                 if (soundgen->soundgenerator_type == CLOUD_TYPE)
                   fb->DetectPitch();
                 auto action =
                     std::make_unique<AudioActionItem>(AudioAction::ADD_BUFFER);
                 action->soundgen_num = soundgen->soundgen_id_;
                 action->fb = std::move(fb);
                 audio_queue.push(std::move(action));
               }
             }
           }
           return evaluator::NULLL;
         })},
    {"monitor", std::make_shared<object::BuiltIn>(
                    [](const std::vector<std::shared_ptr<object::Object>>& args)
                        -> std::shared_ptr<object::Object> {
                      int args_size = args.size();
                      if (args_size == 1) {
                        std::shared_ptr<object::String> filename =
                            std::dynamic_pointer_cast<object::String>(args[0]);
                        auto cwd = fs::current_path();
                        std::string filepath =
                            cwd.generic_string() + "/" + filename->value_;

                        auto action = std::make_unique<AudioActionItem>(
                            AudioAction::MONITOR);
                        action->filepath = filepath;
                        audio_queue.push(std::move(action));
                        repl_queue.push("Monitoring " + filepath);
                      } else
                        std::cerr << "BARF! ARG SIZE SHOULD BE 1 -  SIZE IS "
                                  << args_size << std::endl;
                      return evaluator::NULLL;
                    })},
    {"list_presets",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();

           auto show_paged = [](const std::vector<std::string>& names) {
             std::string out;
             for (const auto& p : names) out += p + "\n";
             repl_queue.push(out);
           };

           if (args_size >= 2) {
             // list_presets(drums, "sd") — per-part drum preset listing
             auto part_arg = std::dynamic_pointer_cast<object::String>(args[1]);
             if (part_arg) {
               auto names = GetDrumPartPresets(part_arg->value_);
               if (!names.empty())
                 show_paged(names);
               else
                 printf("No presets found for part '%s'\n",
                        part_arg->value_.c_str());
             }
           } else if (args_size == 1) {
             auto soundgen =
                 std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
             auto sg_type = soundgen->soundgenerator_type;
             if (HasPresets(sg_type)) {
               show_paged(GetSynthPresets(sg_type));
             }
           }
           return evaluator::NULLL;
         })},
    {"load_preset",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 2) {
             // find out what kind of synth we have
             auto soundgen =
                 std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
             auto preset_name =
                 std::dynamic_pointer_cast<object::String>(args[1]);
             if (soundgen && preset_name) {
               auto action =
                   std::make_unique<AudioActionItem>(AudioAction::LOAD_PRESET);
               action->args = args;
               // read its preset file
               action->preset = GetPreset(soundgen->soundgenerator_type,
                                          preset_name->value_);
               action->preset_name = preset_name->value_;
               audio_queue.push(std::move(action));
             }
           }
           return evaluator::NULLL;
         })},
    {"rand_preset",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();

           std::cout << "YO TAND\n";
           if (args_size >= 1) {
             auto soundgen =
                 std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
             auto sg_type = soundgen->soundgenerator_type;
             std::cout << "SG YTYPE:" << sg_type << std::endl;
             if (HasPresets(sg_type)) {
               std::cout << "YO SG TYPE IS GOOGD\n";
               auto preset_names = GetSynthPresets(sg_type);
               int randy_int = rand() % preset_names.size();
               auto preset = preset_names[randy_int];
               auto preset_name =
                   std::make_shared<object::String>(preset_names[randy_int]);
               args.push_back(preset_name);
               std::cout << "RANDILY GOING FOR :" << preset_names[randy_int]
                         << std::endl;
               auto cmd_name = std::make_shared<object::String>("load");
               args.push_back(cmd_name);
               auto action =
                   std::make_unique<AudioActionItem>(AudioAction::LOAD_PRESET);
               action->args = args;
               // read its preset file
               action->preset_name = preset_name->value_;
               action->preset = GetPreset(soundgen->soundgenerator_type,
                                          preset_name->value_);
               audio_queue.push(std::move(action));
             }
           }
           return evaluator::NULLL;
         })},
    {"save_preset",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size >= 2) {
             auto soundgen =
                 std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
             auto preset_name =
                 std::dynamic_pointer_cast<object::String>(args[1]);
             if (!soundgen || !preset_name) return evaluator::NULLL;

             // Check if preset already exists
             bool force = false;
             if (args_size >= 3) {
               auto flag = std::dynamic_pointer_cast<object::Boolean>(args[2]);
               if (flag) force = flag->value_;
             }
             if (!force && HasPresets(soundgen->soundgenerator_type)) {
               auto existing = GetSynthPresets(soundgen->soundgenerator_type);
               bool found = std::find(existing.begin(), existing.end(),
                                      preset_name->value_) != existing.end();
               if (found) {
                 printf(
                     "Preset '%s' already exists. "
                     "Call save_preset(gen, \"%s\", true) to "
                     "overwrite.\n",
                     preset_name->value_.c_str(), preset_name->value_.c_str());
                 return evaluator::NULLL;
               }
             }

             auto cmd_name = std::make_shared<object::String>("save");
             args.push_back(cmd_name);
             auto action =
                 std::make_unique<AudioActionItem>(AudioAction::SAVE_PRESET);
             action->args = args;
             audio_queue.push(std::move(action));
           }
           return evaluator::NULLL;
         })},
    // save_drum_part(drum, "preset_name", "part")
    // part = bd / sd / hh / oh / cp / fm1 / fm2 / fm3 / lz
    {"save_drum_part",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> args)
             -> std::shared_ptr<object::Object> {
           if (args.size() >= 3) {
             auto soundgen =
                 std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
             auto preset_name =
                 std::dynamic_pointer_cast<object::String>(args[1]);
             auto part = std::dynamic_pointer_cast<object::String>(args[2]);
             if (soundgen && preset_name && part) {
               auto action = std::make_unique<AudioActionItem>(
                   AudioAction::SAVE_DRUM_PART);
               action->args = args;
               action->preset_name = preset_name->value_;
               action->part_name = part->value_;
               audio_queue.push(std::move(action));
             }
           }
           return evaluator::NULLL;
         })},
    // load_drum_part(drum, "preset_name", "part")
    {"load_drum_part",
     std::make_shared<object::BuiltIn>(
         [](std::vector<std::shared_ptr<object::Object>> args)
             -> std::shared_ptr<object::Object> {
           if (args.size() >= 3) {
             auto soundgen =
                 std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
             auto preset_name =
                 std::dynamic_pointer_cast<object::String>(args[1]);
             auto part = std::dynamic_pointer_cast<object::String>(args[2]);
             if (soundgen && preset_name && part) {
               auto action = std::make_unique<AudioActionItem>(
                   AudioAction::LOAD_DRUM_PART);
               action->args = args;
               action->preset_name = preset_name->value_;
               action->part_name = part->value_;
               audio_queue.push(std::move(action));
             }
           }
           return evaluator::NULLL;
         })},
    {"rand",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 0) {
             auto rand_number =
                 static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
             return std::make_shared<object::Number>(rand_number);
           }

           auto soundgen =
               std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (soundgen) {
             auto action = std::make_unique<AudioActionItem>(AudioAction::RAND);
             action->mixer_soundgen_idx = soundgen->soundgen_id_;
             // rand(drums, "sd") — re-roll one drum part only
             if (args.size() >= 2) {
               auto part = std::dynamic_pointer_cast<object::String>(args[1]);
               if (!part || !drum_randomizer::IsPart(part->value_)) {
                 return evaluator::NewError(
                     "rand(drums, part): part must be one of \"bd\", \"sd\", "
                     "\"hh\", \"oh\", \"cp\", \"fm1\", \"fm2\", \"fm3\", "
                     "\"lz\"");
               }
               action->part_name = part->value_;
             }
             audio_queue.push(std::move(action));
             return evaluator::NULLL;
           }

           auto array_obj = std::dynamic_pointer_cast<object::Array>(args[0]);
           if (array_obj) {
             int len_elems = array_obj->elements_.size();
             if (len_elems > 0) {
               int idx = rand() % len_elems;
               return array_obj->elements_[idx];
             }
           }

           auto number = std::dynamic_pointer_cast<object::Number>(args[0]);
           if (number) {
             double rand_number = 0;
             if (number->value_ == 1) {
               rand_number = ((double)rand()) / RAND_MAX;
             } else if (number->value_ > 0) {
               rand_number = rand() % (int)number->value_;
             }
             return std::make_shared<object::Number>(rand_number);
           }

           return evaluator::NULLL;
         })},
    {"rand_sixteenthz",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size > 0) {
             auto nom = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (nom) {
               std::vector<int> noms_added;
               auto return_array = std::make_shared<object::Array>(
                   std::vector<std::shared_ptr<object::Object>>());
               while (noms_added.size() < nom->value_) {
                 int sixt_num = std::rand() % 16;
                 if (std::find(noms_added.begin(), noms_added.end(),
                               sixt_num) == noms_added.end()) {
                   noms_added.push_back(sixt_num);
                   auto num_obj = std::make_shared<object::Number>(sixt_num);
                   return_array->elements_.push_back(num_obj);
                 }
               }
               return return_array;
             }
           } else {
             int sixt_num = std::rand() % 16;
             auto number_obj = std::make_shared<object::Number>(sixt_num);
             return number_obj;
           }
           return evaluator::NULLL;
         })},
    {"perlin", std::make_shared<object::BuiltIn>(
                   [](const std::vector<std::shared_ptr<object::Object>>& args)
                       -> std::shared_ptr<object::Object> {
                     int args_size = args.size();
                     if (args_size == 1) {
                       auto x =
                           std::dynamic_pointer_cast<object::Number>(args[0]);
                       if (x) {
                         auto val = perlinGenerator.noise1D(float(x->value_));
                         auto number_obj =
                             std::make_shared<object::Number>(val);
                         return number_obj;
                       }
                     }
                     return evaluator::NULLL;
                   })},
    {"sort",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           // only implemented for array of Numbers
           if (args.size() == 1) {
             auto array_obj = std::dynamic_pointer_cast<object::Array>(args[0]);

             if (array_obj) {
               std::vector<double> temp_nums;
               for (const auto& e : array_obj->elements_) {
                 auto number = std::dynamic_pointer_cast<object::Number>(e);
                 if (number) {
                   temp_nums.push_back(number->value_);
                 }
               }

               std::sort(temp_nums.begin(), temp_nums.end());
               for (size_t i = 0; i < temp_nums.size(); i++) {
                 auto number = std::dynamic_pointer_cast<object::Number>(
                     array_obj->elements_[i]);
                 if (number) {
                   number->value_ = temp_nums[i];
                 }
               }
             }

             return array_obj;
           }

           return evaluator::NULLL;
         })},
    {"shuffle",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           // only implemented for array of Numbers
           if (args.size() == 1) {
             auto array_obj = std::dynamic_pointer_cast<object::Array>(args[0]);

             if (array_obj) {
               std::vector<double> temp_nums;
               for (const auto& e : array_obj->elements_) {
                 auto number = std::dynamic_pointer_cast<object::Number>(e);
                 if (number) {
                   temp_nums.push_back(number->value_);
                 }
               }
               std::random_device rd;
               std::mt19937 g(rd());

               std::shuffle(temp_nums.begin(), temp_nums.end(), g);
               for (size_t i = 0; i < temp_nums.size(); i++) {
                 auto number = std::dynamic_pointer_cast<object::Number>(
                     array_obj->elements_[i]);
                 if (number) {
                   number->value_ = temp_nums[i];
                 }
               }
             }

             return array_obj;
           }

           return evaluator::NULLL;
         })},
    {"sin", std::make_shared<object::BuiltIn>(
                [](const std::vector<std::shared_ptr<object::Object>>& args)
                    -> std::shared_ptr<object::Object> {
                  int args_size = args.size();
                  if (args_size == 1) {
                    auto x = std::dynamic_pointer_cast<object::Number>(args[0]);
                    if (x) {
                      auto val = sin(x->value_);
                      auto number_obj = std::make_shared<object::Number>(val);
                      return number_obj;
                    }
                  }
                  return evaluator::NULLL;
                })},
    {"cos", std::make_shared<object::BuiltIn>(
                [](const std::vector<std::shared_ptr<object::Object>>& args)
                    -> std::shared_ptr<object::Object> {
                  int args_size = args.size();
                  if (args_size == 1) {
                    auto x = std::dynamic_pointer_cast<object::Number>(args[0]);
                    if (x) {
                      auto val = cos(x->value_);
                      auto number_obj = std::make_shared<object::Number>(val);
                      return number_obj;
                    }
                  }
                  return evaluator::NULLL;
                })},
    {"abs", std::make_shared<object::BuiltIn>(
                [](const std::vector<std::shared_ptr<object::Object>>& args)
                    -> std::shared_ptr<object::Object> {
                  int args_size = args.size();
                  if (args_size == 1) {
                    auto x = std::dynamic_pointer_cast<object::Number>(args[0]);
                    if (x) {
                      auto val = abs(x->value_);
                      auto number_obj = std::make_shared<object::Number>(val);
                      return number_obj;
                    }
                  }
                  return evaluator::NULLL;
                })},
    {"synchz",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 1) {
             auto x = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (x) {
               double val = 0;
               switch ((int)x->value_) {
                 case 2:
                   val = global_mixr->GetHzPerTimingUnit(Quantize::Q2);
                   break;
                 case 4:
                   val = global_mixr->GetHzPerTimingUnit(Quantize::Q4);
                   break;
                 case 8:
                   val = global_mixr->GetHzPerTimingUnit(Quantize::Q8);
                   break;
                 case 16:
                   val = global_mixr->GetHzPerTimingUnit(Quantize::Q16);
                   break;
                 case 32:
                   val = global_mixr->GetHzPerTimingUnit(Quantize::Q32);
                   break;
               }
               auto number_obj = std::make_shared<object::Number>(val);
               return number_obj;
             }
           }
           return evaluator::NULLL;
         })},
    {"scale",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 5) {
             auto x = std::dynamic_pointer_cast<object::Number>(args[0]);
             auto min_in = std::dynamic_pointer_cast<object::Number>(args[1]);
             auto max_in = std::dynamic_pointer_cast<object::Number>(args[2]);
             auto min_out = std::dynamic_pointer_cast<object::Number>(args[3]);
             auto max_out = std::dynamic_pointer_cast<object::Number>(args[4]);
             if (x && min_in && max_in && min_out && max_out) {
               auto ret_val =
                   scaleybum(min_in->value_, max_in->value_, min_out->value_,
                             max_out->value_, x->value_);
               auto number_obj = std::make_shared<object::Number>(ret_val);

               return number_obj;
             }
           }
           return evaluator::NULLL;
         })},
    {"rand_array",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 3) {
             auto length = std::dynamic_pointer_cast<object::Number>(args[0]);
             auto lower_val =
                 std::dynamic_pointer_cast<object::Number>(args[1]);
             auto upper_val =
                 std::dynamic_pointer_cast<object::Number>(args[2]);
             if (length && lower_val && upper_val) {
               int low = lower_val->value_;
               int hi = upper_val->value_;
               if (low > hi) {
                 int tmp = low;
                 low = hi;
                 hi = tmp;
               }

               auto return_array = std::make_shared<object::Array>(
                   std::vector<std::shared_ptr<object::Object>>());
               for (int i = 0; i < length->value_; i++) {
                 auto rand_number = rand() % (int)(hi - low + 1) + low;
                 auto num_obj = std::make_shared<object::Number>(rand_number);
                 return_array->elements_.push_back(num_obj);
               }
               return return_array;
             }
           }
           return evaluator::NULLL;
         })},
    {"rand_steps",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 2) {
             auto length_obj =
                 std::dynamic_pointer_cast<object::Number>(args[0]);
             auto num_steps_obj =
                 std::dynamic_pointer_cast<object::Number>(args[1]);

             if (length_obj && num_steps_obj) {
               int length = std::max(0, (int)length_obj->value_);
               int num_steps =
                   std::clamp((int)num_steps_obj->value_, 0, length);

               // Shuffle the step positions and take the first num_steps,
               // so every step (including 0) can be picked, with no repeats.
               std::vector<int> positions(length);
               for (int i = 0; i < length; i++) positions[i] = i;
               for (int i = 0; i < num_steps; i++) {
                 int j = i + rand() % (length - i);
                 std::swap(positions[i], positions[j]);
               }

               auto return_array = std::make_shared<object::Array>(
                   std::vector<std::shared_ptr<object::Object>>());
               for (int i = 0; i < length; i++) {
                 auto num_obj = std::make_shared<object::Number>(0);
                 return_array->elements_.push_back(num_obj);
               }
               for (int i = 0; i < num_steps; i++) {
                 return_array->elements_[positions[i]] =
                     std::make_shared<object::Number>(1);
               }
               return return_array;
             }
           }
           return evaluator::NULLL;
         })},
    {"bjork", std::make_shared<object::BuiltIn>(
                  [](const std::vector<std::shared_ptr<object::Object>>& args)
                      -> std::shared_ptr<object::Object> {
                    int args_size = args.size();
                    if (args_size == 2) {
                      auto num_pulses_num =
                          std::dynamic_pointer_cast<object::Number>(args[0]);
                      auto seq_length_num =
                          std::dynamic_pointer_cast<object::Number>(args[1]);
                      if (num_pulses_num && seq_length_num) {
                        auto return_array = std::make_shared<object::Array>(
                            std::vector<std::shared_ptr<object::Object>>());

                        int num_pulses = num_pulses_num->value_;
                        int seq_length = seq_length_num->value_;

                        // not dealing with error, just return empty
                        if (num_pulses > seq_length) return return_array;
                        if (seq_length < 1) return return_array;

                        std::vector<int> bjork_num =
                            GenerateBjork(num_pulses, seq_length);

                        if (static_cast<int>(bjork_num.size()) < seq_length)
                          return return_array;

                        for (int i = 0; i < seq_length; i++) {
                          return_array->elements_.push_back(
                              std::make_shared<object::Number>(bjork_num[i]));
                        }
                        return return_array;
                      }
                    }
                    return evaluator::NULLL;
                  })},
    {"gen_perc",
     std::make_shared<
         object::BuiltIn>([](const std::vector<std::shared_ptr<object::Object>>&
                                 args) -> std::shared_ptr<object::Object> {
       (void)args;
       std::string cmd =
           "let prc0 = sample(" + GetRandomSampleNameFromDir("perc") + ")";
       eval_command_queue.push(cmd);
       cmd = "pan prc0 " + std::to_string(GetRandomBetweenNegativeOneAndOne());
       eval_command_queue.push(cmd);

       cmd = "let prc1 = sample(" + GetRandomSampleNameFromDir("perc") + ")";
       eval_command_queue.push(cmd);
       cmd = "pan prc1 " + std::to_string(GetRandomBetweenNegativeOneAndOne());
       eval_command_queue.push(cmd);

       cmd = "let prc2 = sample(" + GetRandomSampleNameFromDir("perc") + ")";
       eval_command_queue.push(cmd);
       cmd = "pan prc2 " + std::to_string(GetRandomBetweenNegativeOneAndOne());
       eval_command_queue.push(cmd);

       cmd = "let prc3 = sample(" + GetRandomSampleNameFromDir("perc") + ")";
       eval_command_queue.push(cmd);
       cmd = "pan prc3 " + std::to_string(GetRandomBetweenNegativeOneAndOne());
       eval_command_queue.push(cmd);

       cmd = "let prc4 = sample(" + GetRandomSampleNameFromDir("perc") + ")";
       eval_command_queue.push(cmd);
       cmd = "pan prc4 " + std::to_string(GetRandomBetweenNegativeOneAndOne());
       eval_command_queue.push(cmd);

       cmd = "let prc5 = sample(" + GetRandomSampleNameFromDir("perc") + ")";
       eval_command_queue.push(cmd);
       cmd = "pan prc5 " + std::to_string(GetRandomBetweenNegativeOneAndOne());
       eval_command_queue.push(cmd);

       cmd = "let prc6 = sample(" + GetRandomSampleNameFromDir("perc") + ")";
       eval_command_queue.push(cmd);
       cmd = "pan prc6 " + std::to_string(GetRandomBetweenNegativeOneAndOne());
       eval_command_queue.push(cmd);

       cmd = "let prc7 = sample(" + GetRandomSampleNameFromDir("perc") + ")";
       eval_command_queue.push(cmd);
       cmd = "pan prc7 " + std::to_string(GetRandomBetweenNegativeOneAndOne());
       eval_command_queue.push(cmd);

       cmd = "let percz = [prc0, prc1, prc2, prc3, prc4, prc5, prc6, prc7]";
       eval_command_queue.push(cmd);

       return evaluator::NULLL;
     })},
    {"drum_kit",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           (void)args;

           std::vector<std::pair<std::string, std::string>> drumz = {
               {"bd", "bd/kick8.aif"},
               {"bdd", "bd/808kick.aif"},
               {"sd", "sd/2snare.aif"},
               {"cp", "cp/clap17.aif"},
               {"hh", "ch/Hihat0002.aif"},
               {"ch", "ch/2hat.aif"},
               {"oh", "oh/dmx_hh_open.aif"},
               {"shkr", "perc/chezShaker.aiff"},
               {"shkr2", "perc/tuffShaker.aiff"},
               {"rim", "rims/rim1.aif"}};

           for (const auto& p : drumz) {
             std::stringstream ss;
             ss << "let " << p.first << " = sample(" << p.second << ");";
             eval_command_queue.push(ss.str());
           }

           return evaluator::NULLL;
         })},
    {"kit",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           (void)args;
           std::string cmd =
               "let sbdrum = drumsynth(); load_preset(sbdrum,\"TR808\");";
           eval_command_queue.push(cmd);

           cmd = "let sb2 = drumsynth(); load_preset(sb2,\"FMZ\");";
           eval_command_queue.push(cmd);

           cmd = "let dx = fm(); vol dx 0.8; load_preset(dx,\"OCWARF2\");";
           eval_command_queue.push(cmd);

           cmd = "let dx2 = fm(); vol dx2 0.7; load_preset(dx2, \"MAW2\");";
           eval_command_queue.push(cmd);

           cmd = "let dx3 = fm(); vol dx3 0.7; load_preset(dx3, \"SMMTH2\");";
           eval_command_queue.push(cmd);

           cmd = "let mo = moog();";
           eval_command_queue.push(cmd);

           return evaluator::NULLL;
         })},
    {"load_dir",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 1) {
             std::shared_ptr<object::String> str_obj =
                 std::dynamic_pointer_cast<object::String>(args[0]);
             if (str_obj) {
               auto dirname = str_obj->value_;
               for (auto& prefix : {"wavs/", "default_wavs/"}) {
                 std::string fulldirname = std::string(prefix) + dirname;
                 if (!fs::exists(fulldirname)) continue;
                 for (auto& p : fs::directory_iterator(fulldirname)) {
                   auto base_filename = p.path().filename().string();
                   if (ShouldIgnore(base_filename)) continue;

                   std::string pathname = dirname + "/" + base_filename;
                   std::string::size_type const dot(
                       base_filename.find_last_of('.'));
                   std::string file_without_extension =
                       base_filename.substr(0, dot);

                   std::string cmd = "let " + file_without_extension +
                                     " = sample(" + pathname + ")";
                   eval_command_queue.push(cmd);
                 }
               }
             }
           }
           return evaluator::NULLL;
         })},
    {"eval_pattern",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 1) {
             auto pat_obj = std::dynamic_pointer_cast<object::Pattern>(args[0]);
             if (pat_obj) {
               auto evaluated_pat = pat_obj->Eval();

               std::shared_ptr<object::Array> return_array =
                   ExtractArrayFromPattern(evaluated_pat);

               return return_array;
             }
           }
           return evaluator::NULLL;
         })},
    {"print_pattern",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 1) {
             auto pat = std::dynamic_pointer_cast<object::Pattern>(args[0]);

             if (pat) {
               auto evaluated_pat = pat->Print();
               auto spat = ExtractStringsFromEvalPattern(evaluated_pat);
               PrintPattern(spat);
               auto stepseq = ShrinkPatternToStepSequence(spat);

               auto return_array = std::make_shared<object::Array>(
                   std::vector<std::shared_ptr<object::Object>>());

               for (int i = 0; i < (int)stepseq.size(); ++i) {
                 auto new_string_obj =
                     std::make_shared<object::String>(stepseq[i]);
                 return_array->elements_.push_back(new_string_obj);
               }
               return return_array;
             } else {
               auto pat_array =
                   std::dynamic_pointer_cast<object::Array>(args[0]);
               if (pat_array) {
                 if (pat_array->elements_.size() == PPBAR) {
                   auto intz = ExtractIntsFromObjectArray(pat_array);
                   PrintPattern(intz);
                   auto stepseq = ShrinkPatternToStepSequence(intz);

                   auto return_array = std::make_shared<object::Array>(
                       std::vector<std::shared_ptr<object::Object>>());

                   for (int i = 0; i < (int)stepseq.size(); ++i) {
                     auto new_num_obj =
                         std::make_shared<object::Number>(stepseq[i]);
                     return_array->elements_.push_back(new_num_obj);
                   }
                   return return_array;
                 } else {
                   return pat_array;
                 }
               }
             }
           }
           return evaluator::NULLL;
         })},
    {"notes_in_key",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size > 0) {
             auto num_obj = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (num_obj) {
               auto return_array = std::make_shared<object::Array>(
                   std::vector<std::shared_ptr<object::Object>>());

               int scale_type = 0;  // MAJOR
               if (args_size == 2) {
                 auto scale_type_obj =
                     std::dynamic_pointer_cast<object::Number>(args[1]);

                 if (scale_type_obj) {
                   scale_type = scale_type_obj->value_;
                 }
               }
               std::vector<int> notez = interpreter_sound_cmds::GetNotesInKey(
                   num_obj->value_, scale_type);

               for (unsigned long i = 0; i < notez.size(); i++) {
                 return_array->elements_.push_back(
                     std::make_shared<object::Number>(notez[i]));
               }
               return return_array;
             }
           }
           return evaluator::NULLL;
         })},
    {"notes_in_chord",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size < 2) {
             std::cerr << "Need a root note and key\n";
             return evaluator::NULLL;
           }

           auto root_note = std::dynamic_pointer_cast<object::Number>(args[0]);
           if (!root_note) {
             std::cerr << "NAE ROOT NOTE! numpty!\n";
             return evaluator::NULLL;
           }
           int root_note_value = root_note->value_;

           auto key = std::dynamic_pointer_cast<object::Number>(args[1]);
           if (!key) {
             std::cerr << "NAE KEY! numpty!\n";
             return evaluator::NULLL;
           }
           int key_value = key->value_;

           int chord_modifier = 0;
           if (args_size > 2) {
             auto mod = std::dynamic_pointer_cast<object::Number>(args[2]);
             if (mod) chord_modifier = mod->value_;
           }

           int key_modifier = 0;
           if (args_size > 3) {
             auto mod = std::dynamic_pointer_cast<object::Number>(args[3]);
             if (mod) key_modifier = mod->value_;
           }

           auto return_array = std::make_shared<object::Array>(
               std::vector<std::shared_ptr<object::Object>>());

           std::vector<int> notez = interpreter_sound_cmds::GetNotesInChord(
               root_note_value, key_value, chord_modifier, key_modifier);

           for (int i = 0; i < (int)notez.size(); i++) {
             return_array->elements_.push_back(
                 std::make_shared<object::Number>(notez[i]));
           }
           return return_array;
           // return evaluator::NULLL;
         })},
    // chord_notes(root, type=0, mod=0)
    // Key-independent chord builder. type: 0=major 1=minor 2=dim 3=power 4=sus2
    // 5=sus4 mod: 0=triad 1=min7 2=maj7 3=inv_min7 4=inv_maj7
    {"chord_notes",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.empty()) return evaluator::NULLL;
           auto root_obj = std::dynamic_pointer_cast<object::Number>(args[0]);
           if (!root_obj) return evaluator::NULLL;

           unsigned int root = static_cast<unsigned int>(root_obj->value_);
           unsigned int chord_type = MAJOR_CHORD;
           unsigned int modification = 0;

           if (args.size() > 1) {
             auto t = std::dynamic_pointer_cast<object::Number>(args[1]);
             if (t) chord_type = static_cast<unsigned int>(t->value_);
           }
           if (args.size() > 2) {
             auto m = std::dynamic_pointer_cast<object::Number>(args[2]);
             if (m) modification = static_cast<unsigned int>(m->value_);
           }

           auto notez = GetMidiNotesInChord(root, chord_type, modification);
           auto arr = std::make_shared<object::Array>(
               std::vector<std::shared_ptr<object::Object>>());
           for (int n : notez)
             arr->elements_.push_back(std::make_shared<object::Number>(n));
           return arr;
         })},
    {"scale_note",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();

           if (args_size >= 2) {
             auto note_to_tune =
                 std::dynamic_pointer_cast<object::Number>(args[0]);

             if (note_to_tune) {
               auto root_num_obj =
                   std::dynamic_pointer_cast<object::Number>(args[1]);
               if (root_num_obj) {
                 int scale_type = 0;  // MAJOR
                 if (args_size == 3) {
                   auto scale_type_obj =
                       std::dynamic_pointer_cast<object::Number>(args[2]);

                   if (scale_type_obj) {
                     scale_type = scale_type_obj->value_;
                   }
                 }

                 std::vector<int> notez =
                     ScaleMelodyToKey({static_cast<int>(note_to_tune->value_)},
                                      root_num_obj->value_, scale_type);

                 if (notez.size() > 0) {
                   auto return_number =
                       std::make_shared<object::Number>(notez[0]);
                   return return_number;
                 }
               }
             }
           }
           return evaluator::NULLL;
         })},
    {"scale_melody",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();

           if (args_size >= 2) {
             auto array_to_tune =
                 std::dynamic_pointer_cast<object::Array>(args[0]);

             if (array_to_tune) {
               auto root_num_obj =
                   std::dynamic_pointer_cast<object::Number>(args[1]);
               if (root_num_obj) {
                 int scale_type = 0;  // MAJOR
                 if (args_size == 3) {
                   auto scale_type_obj =
                       std::dynamic_pointer_cast<object::Number>(args[2]);

                   if (scale_type_obj) {
                     scale_type = scale_type_obj->value_;
                   }
                 }

                 std::vector<int> orig_notes = {};

                 for (const auto& n : array_to_tune->elements_) {
                   auto numbj = std::dynamic_pointer_cast<object::Number>(n);
                   if (numbj) {
                     orig_notes.push_back(numbj->value_);
                   }
                 }

                 std::vector<int> notez = ScaleMelodyToKey(
                     orig_notes, root_num_obj->value_, scale_type);

                 auto return_tuned_array = std::make_shared<object::Array>(
                     std::vector<std::shared_ptr<object::Object>>());

                 for (unsigned long i = 0; i < notez.size(); i++) {
                   return_tuned_array->elements_.push_back(
                       std::make_shared<object::Number>(notez[i]));
                 }
                 return return_tuned_array;
               }
             }
           }
           return evaluator::NULLL;
         })},
    {"fast",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size < 3) {
             std::cerr << "Need a target, an array to play and a speed..\n";
             return evaluator::NULLL;
           }
           int vel = 128;
           int dur = 240;

           for (auto a : args) {
             if (a->Type() == object::DURATION_OBJ) {
               auto dur_obj = std::dynamic_pointer_cast<object::Duration>(a);
               dur = dur_obj->value_;
             } else if (a->Type() == object::VELOCITY_OBJ) {
               auto vel_obj = std::dynamic_pointer_cast<object::Velocity>(a);
               vel = vel_obj->value_;
             }
           }

           auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (sg) {
             auto speed_obj =
                 std::dynamic_pointer_cast<object::Number>(args[2]);
             if (!speed_obj) {
               std::cerr << "NAE SPEED! numpty!\n";
               return evaluator::NULLL;
             }
             play_array_on(args[0], args[1], speed_obj->value_, dur, vel);
           } else {
             auto speed_obj =
                 std::dynamic_pointer_cast<object::Number>(args[1]);
             if (!speed_obj) {
               std::cerr << "NAE SPEED! numpty!\n";
               return evaluator::NULLL;
             }
             play_array(args[0], speed_obj->value_, dur, vel);
           }

           return evaluator::NULLL;
         })},
    {"play_array",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size < 1) {
             std::cerr << "Need an array to play..\n";
             return evaluator::NULLL;
           }

           int vel = 110 + (rand() % 17);
           int dur = 240;

           for (auto a : args) {
             if (a->Type() == object::DURATION_OBJ) {
               auto dur_obj = std::dynamic_pointer_cast<object::Duration>(a);
               dur = dur_obj->value_;
             } else if (a->Type() == object::VELOCITY_OBJ) {
               auto vel_obj = std::dynamic_pointer_cast<object::Velocity>(a);
               vel = vel_obj->value_;
             }
           }
           auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (sg) {
             if (args_size > 1) {
               play_array_on(args[0], args[1], 1, dur, vel);
             } else {
               std::cerr << "OOFT, NEED AN ARRAY TAE PLAY!\n";
             }
           } else {
             play_array(args[0], 1, dur, vel);
           }

           return evaluator::NULLL;
         })},
    {"play_array_over",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size < 2) {
             std::cerr << "Need an array to play and a speed..\n";
             return evaluator::NULLL;
           }
           int vel = 128;
           int dur = 240;

           for (auto a : args) {
             if (a->Type() == object::DURATION_OBJ) {
               auto dur_obj = std::dynamic_pointer_cast<object::Duration>(a);
               dur = dur_obj->value_;
             } else if (a->Type() == object::VELOCITY_OBJ) {
               auto vel_obj = std::dynamic_pointer_cast<object::Velocity>(a);
               vel = vel_obj->value_;
             }
           }
           auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (sg) {
             auto speed_obj =
                 std::dynamic_pointer_cast<object::Number>(args[2]);
             if (speed_obj)
               play_array_on(args[0], args[1], speed_obj->value_, dur, vel);
           } else {
             auto speed_obj =
                 std::dynamic_pointer_cast<object::Number>(args[1]);
             if (speed_obj) play_array(args[0], speed_obj->value_, dur, vel);
           }

           return evaluator::NULLL;
         })},
    {"play_rhythm",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size < 1) {
             std::cerr << "Need an Rhythm Map to play..\n";
             return evaluator::NULLL;
           }

           int vel = 128;
           int dur = 240;

           for (auto a : args) {
             if (a->Type() == object::DURATION_OBJ) {
               auto dur_obj = std::dynamic_pointer_cast<object::Duration>(a);
               dur = dur_obj->value_;
             } else if (a->Type() == object::VELOCITY_OBJ) {
               auto vel_obj = std::dynamic_pointer_cast<object::Velocity>(a);
               vel = vel_obj->value_;
             }
           }
           auto rhythm_map = std::dynamic_pointer_cast<object::Hash>(args[0]);
           if (rhythm_map) {
             for (const auto& [_, value] : rhythm_map->pairs_) {
               play_array_on(value.key_, value.value_, 1, dur, vel);
             }
           }

           return evaluator::NULLL;
         })},
    {"play_map",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size < 1) {
             std::cerr << "Need an map to play..\n";
             return evaluator::NULLL;
           }

           int vel = 110 + (rand() % 17);
           int dur = 240;

           for (auto a : args) {
             if (a->Type() == object::DURATION_OBJ) {
               auto dur_obj = std::dynamic_pointer_cast<object::Duration>(a);
               dur = dur_obj->value_;
             } else if (a->Type() == object::VELOCITY_OBJ) {
               auto vel_obj = std::dynamic_pointer_cast<object::Velocity>(a);
               vel = vel_obj->value_;
             }
           }
           auto sg = std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
           if (sg) {
             if (args_size > 1) {
               play_map_on(args[0], args[1], dur, vel);
             } else {
               std::cerr << "OOFT, NEED A MAP TAE PLAY!\n";
             }
           }
           return evaluator::NULLL;
         })},
    {"type", std::make_shared<object::BuiltIn>(
                 [](const std::vector<std::shared_ptr<object::Object>>& args)
                     -> std::shared_ptr<object::Object> {
                   int args_size = args.size();
                   if (args_size == 1)
                     // repl_queue.push("Type:" + args[0]->Type());
                     return std::make_shared<object::String>(args[0]->Type());

                   return evaluator::NULLL;
                 })},
    {"scramble",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 1) {
             auto array_to_scramble =
                 std::dynamic_pointer_cast<object::Array>(args[0]);

             if (array_to_scramble &&
                 array_to_scramble->elements_.size() == 16) {
               auto return_array = std::make_shared<object::Array>(
                   std::vector<std::shared_ptr<object::Object>>());

               std::vector<std::shared_ptr<object::Object>> vals = {};
               for (int i = 0; i < 16; i++) {
                 auto num = std::dynamic_pointer_cast<object::Number>(
                     array_to_scramble->elements_[i]);
                 if (num) {
                   if (num->value_ > 0) {
                     vals.push_back(array_to_scramble->elements_[i]);
                   }
                 }
               }

               for (int i = 0; i < 16; i++) {
                 if (random() % 100 > 70) {
                   return_array->elements_.push_back(
                       vals[random() % vals.size()]);
                 } else {
                   return_array->elements_.push_back(
                       std::make_shared<object::Number>(0));
                 }
               }

               return return_array;
             }
           }
           return evaluator::NULLL;
         })},
    {"stutter",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 1) {
             auto array_to_stutter =
                 std::dynamic_pointer_cast<object::Array>(args[0]);

             if (array_to_stutter) {
               auto return_array = std::make_shared<object::Array>(
                   std::vector<std::shared_ptr<object::Object>>());

               int read_idx = 0;
               if (array_to_stutter->elements_.size() == PPBAR) {
                 for (int i = 0; i < 16; i++) {
                   for (int j = 0; j < PPBAR / 16; ++j) {
                     return_array->elements_.push_back(
                         array_to_stutter->elements_[read_idx + j]);
                   }
                   if (array_to_stutter->elements_[read_idx] == 0 ||
                       random() % 100 > 47)
                     read_idx += PPBAR / 16;
                 }
               } else {
                 for (int i = 0; i < (int)array_to_stutter->elements_.size();
                      i++) {
                   return_array->elements_.push_back(
                       array_to_stutter->elements_[read_idx]);
                   if (array_to_stutter->elements_[read_idx] == 0 ||
                       random() % 100 > 47)
                     ++read_idx;
                 }
               }

               return return_array;
             } else {
               auto pattern_obj =
                   std::dynamic_pointer_cast<object::Pattern>(args[0]);
               if (pattern_obj) {
                 array_to_stutter =
                     ExtractArrayFromPattern(pattern_obj->Eval());

                 auto return_array = std::make_shared<object::Array>(
                     std::vector<std::shared_ptr<object::Object>>());
                 int read_idx = 0;
                 for (int i = 0; i < 16; i++) {
                   for (int j = 0; j < PPBAR / 16; ++j) {
                     return_array->elements_.push_back(
                         array_to_stutter->elements_[read_idx + j]);
                   }
                   if (array_to_stutter->elements_[read_idx] == 0 ||
                       random() % 100 > 47)
                     read_idx += PPBAR / 16;
                 }

                 return return_array;
               }
             }
           }

           return evaluator::NULLL;
         })},
    {"midi_init",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           (void)args;
           MidiInit(global_mixr.get());
           return evaluator::NULLL;
         })},
    {"midi_assign",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 1) {
             auto soundgen =
                 std::dynamic_pointer_cast<object::SoundGenerator>(args[0]);
             if (soundgen) {
               global_mixr->AssignSoundGeneratorToMidiController(
                   soundgen->soundgen_id_);
             }
           }
           return evaluator::NULLL;
         })},
    {"midi_rec",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           (void)args;
           global_mixr->RecordMidiToggle();
           return evaluator::NULLL;
         })},
    {"midi_print",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           (void)args;
           global_mixr->PrintMidiToggle();
           return evaluator::NULLL;
         })},
    {"midi_reset",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           (void)args;
           global_mixr->ResetMidiRecording();
           return evaluator::NULLL;
         })},
    {"midi_stop",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           (void)args;
           global_mixr->MidiStop();
           return evaluator::NULLL;
         })},
    {"midi_bars",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (!args.empty()) {
             auto num = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (num) global_mixr->SetRecordBars(static_cast<int>(num->value_));
           }
           return evaluator::NULLL;
         })},
    {"midi_loop",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           (void)args;
           global_mixr->MidiLoopToggle();
           return evaluator::NULLL;
         })},
    {"midi_quantize",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int subdivisions = 16;
           if (!args.empty()) {
             auto num = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (num) subdivisions = static_cast<int>(num->value_);
           }
           global_mixr->QuantizeMidiRecording(subdivisions);
           return evaluator::NULLL;
         })},
    {"midi_dump",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           (void)args;
           return std::make_shared<object::MidiArray>(
               global_mixr->RecordingBufferAll());
         })},
    {"midi2array",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 1) {
             auto midi_array =
                 std::dynamic_pointer_cast<object::MidiArray>(args[0]);
             if (midi_array) {
               constexpr int kSteps = 16;
               constexpr int kStepTicks = PPBAR / kSteps;  // 240
               int num_bars = midi_array->num_bars_;

               auto notes_outer = std::make_shared<object::Array>(
                   std::vector<std::shared_ptr<object::Object>>());
               auto durs_outer = std::make_shared<object::Array>(
                   std::vector<std::shared_ptr<object::Object>>());

               for (int bar = 0; bar < num_bars; ++bar) {
                 auto notes_arr = std::make_shared<object::Array>(
                     std::vector<std::shared_ptr<object::Object>>());
                 auto durs_arr = std::make_shared<object::Array>(
                     std::vector<std::shared_ptr<object::Object>>());
                 for (int step = 0; step < kSteps; ++step) {
                   int lo = bar * PPBAR + step * kStepTicks;
                   int hi = lo + kStepTicks;
                   bool found = false;
                   for (auto& e : midi_array->notes_on_) {
                     if (e.playback_tick >= lo && e.playback_tick < hi) {
                       notes_arr->elements_.push_back(
                           std::make_shared<object::Number>(e.data1));
                       durs_arr->elements_.push_back(
                           std::make_shared<object::Number>(e.dur));
                       found = true;
                       break;
                     }
                   }
                   if (!found) {
                     notes_arr->elements_.push_back(
                         std::make_shared<object::Number>(0));
                     durs_arr->elements_.push_back(
                         std::make_shared<object::Number>(0));
                   }
                 }
                 notes_outer->elements_.push_back(notes_arr);
                 durs_outer->elements_.push_back(durs_arr);
               }

               auto result = std::make_shared<object::Array>(
                   std::vector<std::shared_ptr<object::Object>>());
               result->elements_.push_back(notes_outer);
               result->elements_.push_back(durs_outer);
               return result;
             }
           }
           return evaluator::NULLL;
         })},
    {"websock", std::make_shared<object::BuiltIn>(
                    [](const std::vector<std::shared_ptr<object::Object>>& args)
                        -> std::shared_ptr<object::Object> {
                      // websock(true/false) turns the audio stream to
                      // websocket clients (e.g. jsEQ) on/off. The server
                      // itself always runs. websock() just shows status.
                      if (args.size() == 1) {
                        bool on = evaluator::ObjectToNativeBool(args[0]);
                        // Set directly so the status below is current; the
                        // flag is atomic and only read by the audio thread.
                        global_mixr->EnableWebSocket(on);
                      }
                      std::cout << global_mixr->WebsocketStatus() << "\n";
                      return evaluator::NULLL;
                    })},
    {"midi_at",
     std::make_shared<object::BuiltIn>(  // TODO - better name!
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 2) {
             auto midi_array =
                 std::dynamic_pointer_cast<object::MidiArray>(args[0]);
             auto index_at = std::dynamic_pointer_cast<object::Number>(args[1]);
             if (midi_array && index_at) {
               int index_at_val = index_at->value_;
               int lower_midi_index = 240 * index_at_val;
               int higher_midi_index = lower_midi_index + 240;

               for (auto& e : midi_array->notes_on_) {
                 if (e.playback_tick >= lower_midi_index &&
                     e.playback_tick < higher_midi_index) {
                   return std::make_shared<object::Number>(e.data1);
                 }
               }
               return std::make_shared<object::Number>(0);
             }
           }
           return evaluator::NULLL;
         })},
    {"midi_fix",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 1) {
             auto midi_array =
                 std::dynamic_pointer_cast<object::MidiArray>(args[0]);
             if (midi_array) {
               for (auto& e : midi_array->notes_on_) {
                 int new_pos_div = e.playback_tick / 120;
                 e.playback_tick = new_pos_div * 120;
               }
               for (auto& e : midi_array->control_messages_) {
                 int new_pos_div = e.playback_tick / 120;
                 e.playback_tick = new_pos_div * 120;
               }
             }
           }
           return evaluator::NULLL;
         })},
    {"midi_map",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 2) {
             auto id = std::dynamic_pointer_cast<object::Number>(args[0]);
             auto param = std::dynamic_pointer_cast<object::String>(args[1]);
             if (id && param) {
               std::cout << "GOT ID AND PARAM:" << id->value_ << " "
                         << param->value_ << std::endl;
               SendMidiMapping(id->value_, param->value_);
             }
           } else {
             std::cout << "DUMP MIXER MAP\n";
             SendMidiMappingShow();
           }
           return evaluator::NULLL;
         })},
    {"midi2note",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 1) {
             auto midi_val = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (midi_val) {
               std::string note_string = GetNoteFromMidiNum(midi_val->value_);
               return std::make_shared<object::String>(note_string);
             }
           }
           return evaluator::NULLL;
         })},
    {"midi2freq",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 1) {
             auto midi_val = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (midi_val) {
               float freq = Midi2Freq(midi_val->value_);
               return std::make_shared<object::Number>(freq);
             }
           }
           return evaluator::NULLL;
         })},
    {"freq2midi",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() == 1) {
             auto freq = std::dynamic_pointer_cast<object::Number>(args[0]);
             if (freq) {
               int midi = Freq2Midi(freq->value_);
               return std::make_shared<object::Number>(midi);
             }
           }
           return evaluator::NULLL;
         })},
    {"signal_from",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 1) {
             auto signal_generator =
                 std::dynamic_pointer_cast<object::Phasor>(args[0]);
             if (signal_generator) {
               double sig_val = signal_generator->Generate();
               return std::make_shared<object::Number>(sig_val);
             }
           }
           return evaluator::NULLL;
         })},
    {"change_steps",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           int args_size = args.size();
           if (args_size == 2) {
             auto phasor = std::dynamic_pointer_cast<object::Phasor>(args[0]);
             auto num_steps =
                 std::dynamic_pointer_cast<object::Number>(args[1]);
             if (phasor && num_steps) {
               phasor->ChangeSteps(num_steps->value_);
             }
           }
           return evaluator::NULLL;
         })},
    {"reset", std::make_shared<object::BuiltIn>(
                  [](const std::vector<std::shared_ptr<object::Object>>& args)
                      -> std::shared_ptr<object::Object> {
                    int args_size = args.size();
                    if (args_size == 1) {
                      auto signal_generator =
                          std::dynamic_pointer_cast<object::Phasor>(args[0]);
                      if (signal_generator) {
                        signal_generator->Reset();
                      }
                    }
                    return evaluator::NULLL;
                  })},

    // lsys_expand(axiom, rules, generations)
    // axiom: array of int (note indices into a chord/scale)
    // rules: array of arrays — rules[i] is the expansion of symbol i
    // generations: int (3-4 is usually enough; capped at 6 for safety)
    // returns: flat array of ints — wrap with % len(seq) to fit any bar length
    {"lsys_expand",
     std::make_shared<object::BuiltIn>(
         [](const std::vector<std::shared_ptr<object::Object>>& args)
             -> std::shared_ptr<object::Object> {
           if (args.size() != 3) return evaluator::NULLL;
           auto axiom_arr = std::dynamic_pointer_cast<object::Array>(args[0]);
           auto rules_arr = std::dynamic_pointer_cast<object::Array>(args[1]);
           auto gen_num = std::dynamic_pointer_cast<object::Number>(args[2]);
           if (!axiom_arr || !rules_arr || !gen_num) return evaluator::NULLL;

           int generations = std::max(0, std::min((int)gen_num->value_, 6));

           std::vector<std::vector<int>> rules;
           for (const auto& r : rules_arr->elements_) {
             auto rule = std::dynamic_pointer_cast<object::Array>(r);
             if (!rule) return evaluator::NULLL;
             std::vector<int> expansion;
             for (const auto& e : rule->elements_) {
               auto n = std::dynamic_pointer_cast<object::Number>(e);
               if (n) expansion.push_back((int)n->value_);
             }
             rules.push_back(expansion);
           }

           std::vector<int> seq;
           for (const auto& e : axiom_arr->elements_) {
             auto n = std::dynamic_pointer_cast<object::Number>(e);
             if (n) seq.push_back((int)n->value_);
           }

           for (int g = 0; g < generations; g++) {
             std::vector<int> next;
             next.reserve(seq.size() * 3);
             for (int sym : seq) {
               if (sym >= 0 && sym < (int)rules.size()) {
                 for (int s : rules[sym]) next.push_back(s);
               } else {
                 next.push_back(sym);
               }
             }
             seq = std::move(next);
             if (seq.size() > 4096) {
               seq.resize(4096);
               break;
             }
           }

           auto result = std::make_shared<object::Array>(
               std::vector<std::shared_ptr<object::Object>>());
           result->elements_.reserve(seq.size());
           for (int s : seq)
             result->elements_.push_back(std::make_shared<object::Number>(s));
           return result;
         })},
};

// Aliases
const auto kAliases = []() {
  built_ins["puts"] = built_ins["print"];
  return 0;
}();

}  // namespace builtin

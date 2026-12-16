#include <audio_action_queue.h>
#include <defjams.h>
#include <drum_synth.h>
#include <drumsampler.h>
#include <fmsynth.h>
#include <grain_cloud.h>
#include <granular_looper.h>
#include <imagesounder.h>
#include <mixer.h>
#include <subsynth.h>
#include <utils.h>
#include <wavsynth.h>

#include <algorithm>
#include <interpreter/object.hpp>
#include <iostream>
#include <memory>
#include <process.hpp>
#include <sstream>
#include <string>
#include <tsqueue.hpp>
#include <vector>

extern Tsqueue<std::unique_ptr<AudioActionItem>> audio_queue;
extern Tsqueue<int> audio_reply_queue;

namespace {
int AddSoundGenerator(unsigned int type, std::string filepath = "",
                      int loop_mode = 0) {
  std::unique_ptr<SBAudio::SoundGenerator> sg;
  switch (type) {
    case (SUBSYNTH_TYPE):
      sg = std::make_unique<SBAudio::SubSynth>();
      break;
    case (FMSYNTH_TYPE):
      sg = std::make_unique<SBAudio::FMSynth>();
      break;
    case (DRUMSYNTH_TYPE):
      sg = std::make_unique<SBAudio::DrumSynth>();
      break;
    case (LOOPER_TYPE):
      sg = std::make_unique<SBAudio::GranularLooper>(filepath, loop_mode);
      break;
    case (DRUMSAMPLER_TYPE):
      sg = std::make_unique<SBAudio::DrumSampler>(filepath);
      break;
    case (WAVSYNTH_TYPE):
      sg = std::make_unique<SBAudio::WavSynth>();
      break;
    case (IMAGESOUNDER_TYPE):
      sg = std::make_unique<SBAudio::ImageSounder>(filepath);
      break;
    case (CLOUD_TYPE):
      sg = std::make_unique<SBAudio::GrainCloud>(filepath);
      break;
  }
  auto action = std::make_unique<AudioActionItem>(AudioAction::ADD);
  action->soundgenerator_type = type;
  action->sg = std::move(sg);
  action->filepath = filepath;

  audio_queue.push(std::move(action));
  auto sg_index = audio_reply_queue.pop();
  if (sg_index)
    return sg_index.value();
  else
    return -1;
}

}  // namespace

namespace object {

bool IsSoundGenerator(object::ObjectType type) {
  if (type == object::SYNTH_OBJ || type == object::SAMPLE_OBJ ||
      type == object::GRANULAR_OBJ || type == object::IMAGESOUNDER_OBJ ||
      type == object::CLOUD_OBJ)
    return true;
  return false;
}

std::string Number::Inspect() {
  std::stringstream val;
  val << value_;
  return val.str();
}

bool operator<(HashKey const &lhs, HashKey const &rhs) {
  if (lhs.Type() < rhs.Type())
    return true;
  else if (lhs.Type() > rhs.Type())
    return false;
  else  // same type - compare values
  {
    if (lhs.Value() < rhs.Value())
      return true;
    else if (lhs.Value() > rhs.Value())
      return false;
    else  // value_ is equal
      return false;
  }
}

ObjectType Number::Type() {
  return NUMBER_OBJ;
}
object::HashKey Number::GetHashKey() {
  return object::HashKey(Type(), (uint64_t)value_);
}

std::string BitOp::Inspect() {
  return bitop_;
}
std::string BitOp::Type() {
  return BITOP_OBJ;
}

std::string Boolean::Inspect() {
  std::stringstream val;
  val << (value_ ? "true" : "false");
  return val.str();
}
ObjectType Boolean::Type() {
  return BOOLEAN_OBJ;
}
object::HashKey Boolean::GetHashKey() {
  uint64_t val = 0;
  if (value_) val = 1;

  return object::HashKey(Type(), (uint64_t)val);
}

object::HashKey String::GetHashKey() {
  std::hash<std::string> hasher;
  return object::HashKey(Type(), (uint64_t)hasher(value_));
}

std::string Break::Inspect() {
  return "break";
}
ObjectType Break::Type() {
  return BREAK_OBJ;
}

std::string Null::Inspect() {
  return "null";
}
ObjectType Null::Type() {
  return NULL_OBJ;
}

std::string StepSequencer::Inspect() {
  std::stringstream ss;
  ss << "Step Sequencer. count_by:" << steppa_.sequencer_.count_by_
     << " start_at:" << steppa_.sequencer_.start_at_
     << " count_to:" << steppa_.sequencer_.count_to_ << " bounce:"
     << (steppa_.sequencer_.behavior_ == SBAudio::BoundaryBehavior::BounceBack
             ? 1
             : 0)
     << std::endl;
  ss << " [ ";
  for (const auto &i : steppa_.sequence_) ss << i << " ";
  ss << "]";

  return ss.str();
}

ObjectType StepSequencer::Type() {
  return STEP_SEQUENCER_OBJ;
}

FMSynth::FMSynth() {
  soundgen_id_ = AddSoundGenerator(FMSYNTH_TYPE);
  soundgenerator_type = FMSYNTH_TYPE;
}
std::string FMSynth::Inspect() {
  return "FM synth.";
}
ObjectType FMSynth::Type() {
  return SYNTH_OBJ;
}

object::HashKey SoundGenerator::GetHashKey() {
  return object::HashKey(Type(), (uint64_t)soundgen_id_);
}

WavSynth::WavSynth() {
  soundgen_id_ = AddSoundGenerator(WAVSYNTH_TYPE);
  soundgenerator_type = WAVSYNTH_TYPE;
}
std::string WavSynth::Inspect() {
  return "SB synth.";
}
ObjectType WavSynth::Type() {
  return SYNTH_OBJ;
}

SubSynth::SubSynth() {
  soundgen_id_ = AddSoundGenerator(SUBSYNTH_TYPE);
  soundgenerator_type = SUBSYNTH_TYPE;
}
std::string SubSynth::Inspect() {
  return "Moog synth.";
}
ObjectType SubSynth::Type() {
  return SYNTH_OBJ;
}

DrumSynth::DrumSynth() {
  soundgen_id_ = AddSoundGenerator(DRUMSYNTH_TYPE);
  soundgenerator_type = DRUMSYNTH_TYPE;
}
std::string DrumSynth::Inspect() {
  return "Drum synth.";
}
ObjectType DrumSynth::Type() {
  return SYNTH_OBJ;
}

Sample::Sample(std::string sample_path) {
  sample_path_ = sample_path;
  soundgen_id_ = AddSoundGenerator(DRUMSAMPLER_TYPE, sample_path);
  soundgenerator_type = DRUMSAMPLER_TYPE;
}
std::string Sample::Inspect() {
  return "sample.";
}
ObjectType Sample::Type() {
  return SAMPLE_OBJ;
}

Granular::Granular(std::string sample_path, int loop_mode) {
  soundgen_id_ = AddSoundGenerator(LOOPER_TYPE, sample_path, loop_mode);
  soundgenerator_type = LOOPER_TYPE;
}
std::string Granular::Inspect() {
  return "Granular.";
}
ObjectType Granular::Type() {
  return GRANULAR_OBJ;
}
GrainCloud::GrainCloud(std::string sample_path) : path_{sample_path} {
  soundgen_id_ = AddSoundGenerator(CLOUD_TYPE, sample_path);
  soundgenerator_type = CLOUD_TYPE;
}

ImageSounder::ImageSounder(std::string sample_path) {
  soundgen_id_ = AddSoundGenerator(IMAGESOUNDER_TYPE, sample_path);
  soundgenerator_type = IMAGESOUNDER_TYPE;
}

std::string ReturnValue::Inspect() {
  return value_->Inspect();
}
ObjectType ReturnValue::Type() {
  return RETURN_VALUE_OBJ;
}

Error::Error(std::string err_msg) : message_{err_msg} {}
std::string Error::Inspect() {
  return "ERROR: " + message_;
}
ObjectType Error::Type() {
  return ERROR_OBJ;
}

double Phasor::Generate() {
  signal_ = scale(counter_, 0, steps_, 0, 1);
  counter_++;
  if (counter_ == steps_) counter_ = 0;
  return signal_;
}

ObjectType Phasor::Type() {
  return PHASOR_OBJ;
}
std::string Phasor::Inspect() {
  std::stringstream reply;
  reply << "phasor. freq:" << steps_;
  return reply.str();
}

void Phasor::Reset() {
  counter_ = 0;
}

void Phasor::ChangeSteps(int num_steps) {
  steps_ = num_steps;
  Reset();
}

ObjectType Function::Type() {
  return FUNCTION_OBJ;
}
std::string Function::Inspect() {
  std::stringstream params;
  int len = parameters_.size();
  int i = 0;
  for (auto &p : parameters_) {
    params << p->String();
    if (i < len - 1) params << ", ";
    i++;
  }
  std::stringstream return_val;
  return_val << "fn(" << params.str() << ") {\n";
  return_val << body_->String() << "\n)";
  return_val << "}\n";

  return return_val.str();
}

ObjectType Computation::Type() {
  return COMPUTATION_OBJ;
}
std::string Computation::Inspect() {
  std::stringstream params;
  int len = parameters_.size();
  int i = 0;
  for (auto &p : parameters_) {
    params << p->String();
    if (i < len - 1) params << ", ";
    i++;
  }
  std::stringstream return_val;
  return_val << "comp(" << params.str() << ") \n";
  return_val << "setup() {\n" << setup_->String() << "}\n";
  return_val << "run() {\n" << run_->String() << "}\n";

  return return_val.str();
}

std::string At::Inspect() {
  std::stringstream val;
  val << value_;
  return val.str();
}
ObjectType At::Type() {
  return AT_OBJ;
}

std::string Duration::Inspect() {
  std::stringstream val;
  val << value_;
  return val.str();
}
ObjectType Duration::Type() {
  return DURATION_OBJ;
}

std::string Velocity::Inspect() {
  std::stringstream val;
  val << value_;
  return val.str();
}
ObjectType Velocity::Type() {
  return VELOCITY_OBJ;
}

std::string Row::Inspect() {
  std::stringstream val;
  val << value_;
  return val.str();
}
ObjectType Row::Type() {
  return ROW_OBJ;
}

ObjectType ForLoop::Type() {
  return FORLOOP_OBJ;
}
std::string ForLoop::Inspect() {
  return "FOR LOOP";
}

MidiArray::MidiArray(MultiEventMidiPattern events) : events_{events} {
  for (int i = 0; i < PPBAR; i++) {
    for (auto &e : events_[i]) {
      e.playback_tick = i;  // i is the tick within the bar
      if (e.event_type == MIDI_ON)
        notes_on_.push_back(e);
      else if (e.event_type == MIDI_CONTROL)
        control_messages_.push_back(e);
      // MIDI_OFF not stored in recording_buffer_; dur already set on MIDI_ON
    }
  }
  std::sort(notes_on_.begin(), notes_on_.end());
  std::sort(control_messages_.begin(), control_messages_.end());
}

MidiArray::MidiArray(const std::vector<MultiEventMidiPattern> &bars) {
  num_bars_ = static_cast<int>(bars.size());
  for (int bar = 0; bar < num_bars_; ++bar) {
    const auto &pat = bars[bar];
    for (int i = 0; i < PPBAR; i++) {
      for (auto e : pat[i]) {
        e.playback_tick = bar * PPBAR + i;
        if (e.event_type == MIDI_ON)
          notes_on_.push_back(e);
        else if (e.event_type == MIDI_CONTROL)
          control_messages_.push_back(e);
      }
    }
  }
  std::sort(notes_on_.begin(), notes_on_.end());
  std::sort(control_messages_.begin(), control_messages_.end());
}

ObjectType MidiArray::Type() {
  return MIDI_ARRAY;
}

std::string MidiArray::Inspect() {
  std::stringstream ss;
  ss << "{";
  for (unsigned long i = 0; i < notes_on_.size(); i++) {
    auto e = notes_on_[i];
    ss << e.playback_tick << ":\"" << e.data1 << ":" << e.data2 << ":" << e.dur
       << "\"";
    if (i != notes_on_.size() - 1) {
      ss << ", ";
    }
  }
  ss << "}";
  return ss.str();
}

std::string Array::Inspect() {
  std::stringstream elems;
  int len = elements_.size();
  int i = 0;
  for (auto &e : elements_) {
    elems << e->Inspect();
    if (i < len - 1) {
      elems << ", ";
      if (i % 4 == 3) {
        elems << " ";
      }
    }
    i++;
  }
  std::stringstream return_val;
  return_val << "[" << elems.str() << "]";

  return return_val.str();
}

Environment::Entries Environment::Snapshot() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return Entries(store_.begin(), store_.end());
}

std::string Environment::ListFuncsAndGen() {
  std::stringstream ss;

  Entries entries;
  for (auto &it : Snapshot()) {
    if (it.second->Type() == "FUNCTION" || it.second->Type() == "COMPUTATION")
      entries.push_back(std::move(it));
  }

  std::sort(entries.begin(), entries.end(),
            [](const auto &a, const auto &b) { return a.first < b.first; });

  for (const auto &[key, funk] : entries) {
    if (funk->Type() == "FUNCTION") {
      ss << ANSI_COLOR_WHITE << key << COOL_COLOR_PINK << " = fn()"
         << std::endl;
    } else if (funk->Type() == "COMPUTATION") {
      ss << ANSI_COLOR_WHITE << key << COOL_COLOR_YELLOW << " = comp()"
         << std::endl;
    }
  }
  ss << ANSI_COLOR_RESET;
  return ss.str();
}
std::string Environment::DebugLocked() const {
  std::stringstream ss;
  for (const auto &it : store_) {
    if (IsSoundGenerator(it.second->Type())) {
      // no-op - sg ps happens in mixer.
    } else if (it.second->Type() == "FUNCTION" ||
               it.second->Type() == "COMPUTATION") {
      // no-op
    } else {
      if (it.first == "rhythms_int") {
        // ignore! too messy!
      } else {
        ss << ANSI_COLOR_WHITE << it.first << COOL_COLOR_GREEN << " = "
           << it.second->Inspect() << std::endl;
      }
    }
  }
  ss << ANSI_COLOR_RESET;
  return ss.str();
}

void Environment::SoundGeneratorsLocked(
    std::map<int, std::string> *by_id,
    std::map<std::string, int> *by_name) const {
  for (const auto &it : store_) {
    if (!IsSoundGenerator(it.second->Type())) continue;
    // A plain dynamic_cast: no shared_ptr copy, so nothing here can end up
    // owning (and later destroying) an object.
    auto *gen = dynamic_cast<object::SoundGenerator *>(it.second.get());
    if (!gen) continue;
    if (by_id) by_id->insert({gen->soundgen_id_, it.first});
    if (by_name) by_name->insert({it.first, gen->soundgen_id_});
  }
}

std::string Environment::Debug() {
  std::lock_guard<std::mutex> lock(mutex_);
  return DebugLocked();
}

bool Environment::TryDebug(std::string *out) const {
  std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);
  if (!lock.owns_lock()) return false;
  *out = DebugLocked();
  return true;
}

std::map<std::string, int> Environment::GetSoundGeneratorsByName() {
  std::map<std::string, int> soundgens;
  std::lock_guard<std::mutex> lock(mutex_);
  SoundGeneratorsLocked(nullptr, &soundgens);
  return soundgens;
}

std::map<int, std::string> Environment::GetSoundGeneratorsById() {
  std::map<int, std::string> soundgens;
  std::lock_guard<std::mutex> lock(mutex_);
  SoundGeneratorsLocked(&soundgens, nullptr);
  return soundgens;
}

bool Environment::TryGetSoundGenerators(
    std::map<int, std::string> *by_id,
    std::map<std::string, int> *by_name) const {
  std::map<int, std::string> ids;
  std::map<std::string, int> names;
  {
    std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock()) return false;
    SoundGeneratorsLocked(&ids, &names);
  }
  if (by_id) *by_id = std::move(ids);
  if (by_name) *by_name = std::move(names);
  return true;
}

std::shared_ptr<Object> Environment::Get(std::string name) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    auto entry = store_.find(name);
    if (entry != store_.end()) return entry->second;
  }
  // Not here: ask the enclosing scope, without holding this scope's lock.
  if (outer_env_) return outer_env_->Get(name);
  return nullptr;
}

std::shared_ptr<Object> Environment::Set(std::string key,
                                         std::shared_ptr<Object> val,
                                         bool create) {
  if (val->Type() == "NUMBER") {
    // make copy of value
    auto num_obj = std::dynamic_pointer_cast<object::Number>(val);
    if (!num_obj) {
      std::cerr << "OOFt, SOMETHING UP\n";
      return nullptr;
    }
    // make a copy - don't want to change original val
    auto num_copy = std::make_shared<object::Number>(num_obj->value_);

    val = num_copy;
  }

  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (create) {
      store_[key] = val;
      return val;
    }
    auto entry = store_.find(key);
    if (entry != store_.end()) {
      entry->second = val;
      return val;
    }
  }
  // Not here: update the enclosing scope, without holding this scope's lock.
  if (outer_env_) return outer_env_->Set(key, val, create);
  std::cerr << key << " not found.\n";
  return nullptr;
}

std::string Hash::Inspect() {
  std::stringstream out;
  std::vector<std::string> pairs;
  for (auto const &it : pairs_) {
    pairs.push_back(it.second.key_->Inspect() + ": " +
                    it.second.value_->Inspect());
  }

  int pairs_size = pairs.size();
  out << "{";
  for (int i = 0; i < pairs_size; i++) {
    out << pairs[i];
    if (i != pairs_size - 1) out << ", ";
  }
  out << "}";

  return out.str();
}

}  // namespace object

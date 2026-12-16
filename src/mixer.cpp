#include <audio_action_queue.h>
#include <defjams.h>
#include <drum_synth.h>
#include <drumsampler.h>
#include <dsp/sbfft.h>
#include <event_queue.h>
#include <fmsynth.h>
#include <fx/djeq.h>
#include <fx/envelope.h>
#include <fx/fx.h>
#include <fx/reverb.h>
#include <granular_looper.h>
#include <mixer.h>
#include <obliquestrategies.h>
#include <portaudio.h>
#include <portmidi.h>
#include <soundgenerator.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <subsynth.h>
#include <unistd.h>
#include <utils.h>

#include <cmath>
#include <deque>
#include <filereader.hpp>
#include <interpreter/object.hpp>
#include <interpreter/sound_cmds.hpp>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <tsqueue.hpp>

namespace {

std::vector<std::string> env_names = {"att", "dec", "rel"};

std::pair<double, double> GetBoundaries(const std::string &param) {
  if (param.find("pct") != std::string::npos) return std::make_pair(0, 100);
  if (std::any_of(env_names.begin(), env_names.end(),
                  [&param](const std::string &p) {
                    return param.find(p) != std::string::npos;
                  })) {
    return std::make_pair(1, 5000);
  }
  if (param.find("fc") != std::string::npos) return std::make_pair(80, 1800);
  if (param.find("fq") != std::string::npos) return std::make_pair(0.5, 9.7);
  if (param.find("det") != std::string::npos) return std::make_pair(-100, 100);
  if (param.find("int") != std::string::npos) return std::make_pair(-1, 1);
  if (param.find("rate") != std::string::npos) return std::make_pair(0.02, 20);
  if (param.find("ratio") != std::string::npos)
    return std::make_pair(-0.99, 0.99);
  if (param.find("rat") != std::string::npos) return std::make_pair(0.1, 26);
  if (param.find("out") != std::string::npos) return std::make_pair(0, 100);
  if (param.find("algo") != std::string::npos) return std::make_pair(0, 7);
  if (param.find("grain") != std::string::npos) return std::make_pair(0, 100);
  if (param.find("wav") != std::string::npos) return std::make_pair(0, 7);
  if (param.find("porta") != std::string::npos) return std::make_pair(0, 5000);
  if (param.find("delayms") != std::string::npos)
    return std::make_pair(0, 2000);
  if (param.find("fb") != std::string::npos) return std::make_pair(0, 99);
  if (param.find("wetmx") != std::string::npos) return std::make_pair(0, 0.99);

  return std::make_pair(0, 1);
}

}  // namespace

std::unique_ptr<Mixer> global_mixr;
extern std::shared_ptr<object::Environment> global_env;
extern Tsqueue<event_queue_item> process_event_queue;
extern Tsqueue<std::string> repl_queue;
extern Tsqueue<std::unique_ptr<AudioActionItem>> audio_queue;
extern Tsqueue<int> audio_reply_queue;
extern Tsqueue<std::string> eval_command_queue;

Action::Action(double start_val, double end_val, int time_taken_ticks,
               std::string action_to_take)
    : start_val_{start_val},
      end_val_{end_val},
      cur_val_{start_val},
      time_taken_ticks_{time_taken_ticks},
      action_to_take_{action_to_take} {
  // Detect if this is a volume action - use logarithmic interpolation
  if (action_to_take_.find("vol") != std::string::npos) {
    interpolation_type_ = InterpolationType::Logarithmic;
  }

  if (time_taken_ticks_ == 0) {
    incr_ = 1;
  } else {
    double diff = std::abs(start_val_ - end_val_);
    incr_ = diff / time_taken_ticks_;
  }
  if (start_val_ > end_val_) {
    dir_ = 0;  // downward
    incr_ *= -1;
  }
  if (incr_ == 0) {
    std::cout << "Nah mate, nae zeros allowed!\n";
  } else {
    active_ = true;
  }
}

void Action::Run() {
  if (active_) {
    elapsed_ticks_++;

    if (interpolation_type_ == InterpolationType::Logarithmic) {
      // Exponential interpolation for volume (logarithmic perception)
      if (elapsed_ticks_ >= time_taken_ticks_) {
        cur_val_ = end_val_;
        active_ = false;
      } else if (start_val_ > 0 && end_val_ > 0) {
        // Safe to use exponential interpolation
        double progress =
            static_cast<double>(elapsed_ticks_) / time_taken_ticks_;
        double ratio = end_val_ / start_val_;
        cur_val_ = start_val_ * std::pow(ratio, progress);
      } else {
        // Fall back to linear if either value is 0 or negative
        cur_val_ += incr_;
        if ((dir_ && (cur_val_ >= end_val_)) ||
            (!dir_ && (cur_val_ <= end_val_))) {
          cur_val_ = end_val_;
          active_ = false;
        }
      }
    } else {
      // Linear interpolation (default)
      cur_val_ += incr_;
      if ((dir_ && (cur_val_ >= end_val_)) ||
          (!dir_ && (cur_val_ <= end_val_))) {
        cur_val_ = end_val_;
        active_ = false;
      }
    }

    std::string new_cmd =
        ReplaceString(action_to_take_, "%", std::to_string(cur_val_));
    eval_command_queue.try_push(new_cmd);
  }
}

Mixer::Mixer() {
  UpdateBpm(DEFAULT_BPM);
  solo_gain_.fill(1.0);
  solo_gain_target_.fill(1.0);

  for (int i = 0; i < MAX_NUM_PROC; i++)
    processes_[i] = std::make_shared<Process>();
  proc_initialized_ = true;

  fx_[0] = std::make_shared<StereoDelay>();
  fx_[1] = std::make_shared<Reverb>();
  fx_[2] = std::make_shared<DjEq>();

  // the lifetime of these booleans is a single sample
  timing_info.cur_sample = -1;
  timing_info.midi_tick = -1;
  timing_info.sixteenth_note_tick = -1;
  timing_info.loop_beat = 0;
  timing_info.time_of_next_midi_tick = 0;
  timing_info.has_started = false;
  timing_info.is_midi_tick = true;
  timing_info.is_start_of_loop = true;
  timing_info.is_end_of_loop = false;
  timing_info.is_thirtysecond = true;
  timing_info.is_twentyfourth = true;
  timing_info.is_sixteenth = true;
  timing_info.is_twelth = true;
  timing_info.is_eighth = true;
  timing_info.is_sixth = true;
  timing_info.is_quarter = true;
  timing_info.is_third = true;

  std::string contents = ReadFileContents(kStartupConfigFile);
  eval_command_queue.push(contents);
}

std::string Mixer::StatusMixr() {
  std::stringstream ss;

  // Center plain-text content within a 80-char line padded with ':'
  auto center80 = [&ss](const std::string &content) {
    constexpr int W = 80;
    int pad =
        W - static_cast<int>(content.size()) - 2;  // 2 for surrounding spaces
    if (pad < 4) pad = 4;                          // minimum 2 colons each side
    int left = pad / 2;
    int right = pad - left;
    ss << COOL_COLOR_GREEN << std::string(left, ':') << ' ' << COOL_COLOR_ORANGE
       << content << COOL_COLOR_GREEN << ' ' << std::string(right, ':') << '\n';
  };

  // Global sends — always shown; this line replaces the plain bottom separator
  // from get_string_logo() so the values are always visible without noise.
  {
    char gbuf[128];
    std::snprintf(
        gbuf, sizeof(gbuf),
        "grev:%.2f grvfb:%.2f  gdly:%.2f gdlfb:%.2f  geq:%.2f geqfb:%.2f",
        global_reverb_send_, global_reverb_feedback_, global_delay_send_,
        global_delay_feedback_, global_eq_send_, global_eq_feedback_);
    center80(gbuf);
  }

  // Build "sends: name:lvl ..." string for generators routing to mixer FX idx
  auto route_str = [&](int fx_idx) -> std::string {
    if (!global_env) return "";
    auto by_id = global_env->GetSoundGeneratorsById();
    if (by_id.empty()) return "";
    std::string out;
    if (sound_generators_mutex_.try_lock_shared()) {
      int count = sound_generators_idx_.load();
      for (auto &[id, name] : by_id) {
        if (id >= 0 && id < count && sound_generators_[id]) {
          double send = sound_generators_[id]->mixer_fx_send_intensity_[fx_idx];
          if (send > 0.01) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.1f", send);
            if (!out.empty()) out += ' ';
            out += name + ':' + buf;
          }
        }
      }
      sound_generators_mutex_.unlock_shared();
    }
    return out.empty() ? "" : "sends: " + out;
  };

  if (fx_[0]) {
    center80(fx_[0]->Status());
    auto r = route_str(0);
    if (!r.empty()) center80(r);
  }
  if (fx_[1]) {
    center80(fx_[1]->Status());
    auto r = route_str(1);
    if (!r.empty()) center80(r);
  }
  if (fx_[2]) {
    center80(fx_[2]->Status());
    auto r = route_str(2);
    if (!r.empty()) center80(r);
  }
  if (global_env) {
    center80("xfader " + xfader_.Status(global_env->GetSoundGeneratorsById()));
  }
  center80(master_comp_.Status());

  ss << ANSI_COLOR_WHITE;
  return ss.str();
}

std::string Mixer::StatusProcz(bool all) {
  std::stringstream ss;
  ss << COOL_COLOR_ORANGE << "\n[" << ANSI_COLOR_WHITE << "Procz"
     << COOL_COLOR_ORANGE << "]\n";

  for (int i = 0; i < MAX_NUM_PROC; i++) {
    // Make a copy of the shared_ptr to avoid races
    auto p = processes_[i];
    if (!p) continue;  // Skip if null

    // Check if we should display this process
    if (p->active_ || all) {
      ss << ANSI_COLOR_WHITE << "p" << i << ANSI_COLOR_RESET << " "
         << p->Status() << std::endl;
    }
  }

  return ss.str();
}
std::string Mixer::StatusEnv() {
  std::stringstream ss;
  ss << COOL_COLOR_GREEN << "\n[" << ANSI_COLOR_WHITE << "Varz"
     << COOL_COLOR_GREEN << "]" << std::endl;

  if (!global_env) {
    ss << ANSI_COLOR_RED << "ERROR: global_env is null!" << ANSI_COLOR_RESET
       << std::endl;
    return ss.str();
  }

  ss << global_env->Debug();

  // Get the name->index mapping (this doesn't need the sg mutex)
  std::map<std::string, int> soundgens = global_env->GetSoundGeneratorsByName();

  // Read from cached status - no need to lock sound_generators_mutex_
  std::lock_guard<std::mutex> lock(cached_status_mutex_);

  for (auto &[var_name, sg_idx] : soundgens) {
    if (sg_idx >= 0 && sg_idx < cached_sg_count_.load()) {
      ss << ANSI_COLOR_WHITE << var_name << ANSI_COLOR_RESET " = ";

      size_t margin_size = var_name.length() + 3;  // " = "
      std::string margin(margin_size, ' ');

      auto &cached = cached_sg_status_[sg_idx];

      std::stringstream sgss(cached.status);
      std::string sg_status_line;
      bool first_line = true;
      while (std::getline(sgss, sg_status_line)) {
        if (!first_line) {
          ss << margin;
        }
        ss << sg_status_line << std::endl;
        first_line = false;
      }

      // Read from cached FX status
      for (int i = 0; i < cached.effects_num; i++) {
        ss << margin << ANSI_COLOR_WHITE << "fx" << i << " ";
        if (cached.fx[i].enabled)
          ss << COOL_COLOR_YELLOW;
        else
          ss << ANSI_COLOR_RESET;

        size_t fx_margin_size = margin.length() + 4;
        std::string fx_margin(fx_margin_size, ' ');
        std::stringstream fxss(cached.fx[i].status);
        std::string status_line;
        bool first_line = true;
        while (std::getline(fxss, status_line)) {
          if (!first_line) {
            ss << fx_margin;
          }
          ss << status_line << std::endl;
          first_line = false;
        }
      }

      // Show mixer FX send intensities if any are non-zero
      {
        static const char *kFxNames[] = {"dly", "rev", "dst"};
        std::string sends;
        for (int i = 0; i < kMixerNumSendFx; i++) {
          double lvl = cached.mixer_sends[i];
          if (lvl > 0.0) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%s:%.2f", kFxNames[i], lvl);
            if (!sends.empty()) sends += ' ';
            sends += buf;
          }
        }
        if (!sends.empty()) {
          ss << margin << COOL_COLOR_GREEN << "sends: " << ANSI_COLOR_WHITE
             << sends << '\n';
        }
      }

      ss << ANSI_COLOR_RESET;
    }
  }
  return ss.str();
}

std::string Mixer::StatusSgz(bool all) {
  std::stringstream ss;

  // Read from cached status - no need to lock sound_generators_mutex_
  std::lock_guard<std::mutex> lock(cached_status_mutex_);

  int count = cached_sg_count_.load();
  if (count > 0) {
    ss << COOL_COLOR_GREEN << "\n[" << ANSI_COLOR_WHITE << "sound generators"
       << COOL_COLOR_GREEN << "]\n";

    for (int i = 0; i < count; i++) {
      auto &cached = cached_sg_status_[i];
      if ((cached.active && cached.volume > 0.0) || all) {
        ss << COOL_COLOR_GREEN << "[" << ANSI_COLOR_WHITE << "s" << i
           << COOL_COLOR_GREEN << "] " << ANSI_COLOR_RESET;
        ss << cached.info << ANSI_COLOR_RESET << "\n";

        if (cached.effects_num > 0) {
          ss << "      ";
          for (int j = 0; j < cached.effects_num; j++) {
            if (cached.fx[j].enabled)
              ss << COOL_COLOR_YELLOW;
            else
              ss << ANSI_COLOR_RESET;
            ss << "\n[fx " << i << ":" << j << cached.fx[j].status << "]";
          }
          ss << ANSI_COLOR_RESET;
        }
        ss << "\n\n";
      }
    }
  }
  return ss.str();
}

void Mixer::PrintFuncAndGenInfo() {
  std::stringstream ss;
  ss << global_env->ListFuncsAndGen();
  repl_queue.push(ss.str());
}

void Mixer::Ps(bool all) {
  std::stringstream ss;
  ss << get_string_logo();
  ss << StatusMixr();
  ss << StatusEnv();
  ss << StatusProcz();
  // ss << mixer_status_procz(mixr, all);
  ss << ANSI_COLOR_RESET;

  if (all) ss << StatusSgz(all);

  repl_queue.push(ss.str());
}

void Mixer::Now() {
  audio_reply_queue.push(timing_info.midi_tick);
}

void Mixer::EmitEvent(broadcast_event event) {
  event_queue_item ev;
  ev.type = Event::TIMING_EVENT;
  ev.timing_info = timing_info;
  process_event_queue.push(ev);

  std::shared_lock<std::shared_mutex> lock(
      sound_generators_mutex_);  // Shared lock for read
  for (int i = 0; i < sound_generators_idx_; i++) {
    auto &sg = sound_generators_[i];
    if (sg) {
      sg->EventNotify(event, timing_info);
      if (sg->effects_num > 0) {
        // Shared lock to safely read effects array
        std::shared_lock<std::shared_mutex> fx_lock(sg->effects_mutex_);
        for (int j = 0; j < sg->effects_num; j++) {
          if (sg->effects_[j]) {
            auto f = sg->effects_[j];
            f->EventNotify(event, timing_info);
          }
        }
      }
    }
  }
}

void Mixer::UpdateBpm(int new_bpm) {
  bpm = new_bpm;
  bpm_to_be_updated = new_bpm;
  timing_info.bpm = bpm;
  // timing_info.frames_per_midi_tick = (60.0 / bpm * SAMPLE_RATE) / PPQN;
  timing_info.frames_per_midi_tick = (bpm / 60.0 * SAMPLE_RATE) / PPQN;
  timing_info.loop_len_in_frames = timing_info.frames_per_midi_tick * PPBAR;
  timing_info.loop_len_in_ticks = PPBAR;

  // hmm, not sure if these are correct!
  timing_info.ms_per_midi_tick = 60000.0 / (bpm * PPQN);
  timing_info.midi_ticks_per_ms = PPQN / (60000.0 / bpm);

  timing_info.size_of_thirtysecond_note =
      (PPSIXTEENTH / 2) * timing_info.frames_per_midi_tick;
  timing_info.size_of_sixteenth_note =
      timing_info.size_of_thirtysecond_note * 2;
  timing_info.size_of_eighth_note = timing_info.size_of_sixteenth_note * 2;
  timing_info.size_of_quarter_note = timing_info.size_of_eighth_note * 2;

  EmitEvent((broadcast_event){.type = TIME_BPM_CHANGE, .sequencer_src = 0});
}

void Mixer::VolChange(float vol) {
  if (vol >= 0.0 && vol <= 1.0) {
    volume = vol;
  }
}

void Mixer::VolChange(int sg, float vol) {
  if (!IsValidSoundgenNum(sg)) {
    printf("Nah mate, returning\n");
    return;
  }
  sound_generators_[sg]->SetVolume(vol);
}

void Mixer::PanChange(int sg, float val) {
  if (!IsValidSoundgenNum(sg)) {
    printf("Nah mate, returning\n");
    return;
  }
  sound_generators_[sg]->SetPan(val);
}

void Mixer::AddSoundGenerator(std::unique_ptr<SBAudio::SoundGenerator> sg) {
  std::unique_lock<std::shared_mutex> lock(
      sound_generators_mutex_);  // Exclusive lock for write
  int soundgen_id = sound_generators_idx_;
  if (soundgen_id < MAX_NUM_SOUND_GENERATORS) {
    sg->soundgen_id_ = soundgen_id;
    sound_generators_[sound_generators_idx_++] = std::move(sg);
  } else {
    std::cout << "NAH, FULL MATe!\n";
    soundgen_id = -1;
  }
  audio_reply_queue.push(soundgen_id);
}

void Mixer::MidiTick() {
  timing_info.is_thirtysecond = false;
  timing_info.is_twentyfourth = false;
  timing_info.is_sixteenth = false;
  timing_info.is_twelth = false;
  timing_info.is_eighth = false;
  timing_info.is_sixth = false;
  timing_info.is_quarter = false;
  timing_info.is_third = false;
  timing_info.is_start_of_loop = false;
  timing_info.is_end_of_loop = false;

  int cur_tick = timing_info.midi_tick % PPBAR;
  if (cur_tick == 0) {
    timing_info.is_start_of_loop = true;
  }
  if (cur_tick == PPBAR - 1) {
    timing_info.is_end_of_loop = true;
  }

  if (timing_info.midi_tick % 120 == 0) {
    timing_info.is_thirtysecond = true;

    if (timing_info.midi_tick % 240 == 0) {
      timing_info.is_sixteenth = true;
      timing_info.sixteenth_note_tick++;

      if (timing_info.midi_tick % 480 == 0) {
        timing_info.is_eighth = true;

        if (timing_info.midi_tick % PPQN == 0) {
          timing_info.is_quarter = true;
        }
      }
    }
  }

  CheckForAudioActionQueueMessages();
  CheckForExternalMidiEvents();

  if (midi_loop_) {
    PlaybackMidiLoopTick();
  }

  midi_tick_ = timing_info.midi_tick;
  repl_queue.push("tick:" + std::to_string(timing_info.midi_tick));
  if (timing_info.is_sixteenth) EmitTimingDisplay();
  EmitEvent((broadcast_event){.type = TIME_MIDI_TICK, .sequencer_src = 0});
  // lo_send(processing_addr, "/bpm", NULL);
  CheckForDelayedEvents();

  RunScheduledActions();

  // Update cached status on every beat for lock-free status reads
  if (timing_info.is_quarter) {
    UpdateCachedStatus();
  }
}

// GenNext implementation moved to header as template function

void Mixer::UpdateCachedStatus() {
  // Called from audio thread on every beat - updates cached status info
  // Uses try_lock to never block the audio thread
  if (!cached_status_mutex_.try_lock()) {
    return;  // Skip this update if UI thread is reading
  }

  // We have the sound_generators_mutex_ shared lock from GenNext context
  // but we're in MidiTick which doesn't hold it, so we need to acquire it
  if (!sound_generators_mutex_.try_lock_shared()) {
    cached_status_mutex_.unlock();
    return;  // Skip if we can't get the lock
  }

  int count = sound_generators_idx_.load();
  for (int i = 0; i < count; i++) {
    auto &sg = sound_generators_[i];
    if (sg) {
      cached_sg_status_[i].info = sg->Info();
      cached_sg_status_[i].status = sg->Status();
      cached_sg_status_[i].active = sg->active;
      cached_sg_status_[i].volume = sg->GetVolume();
      cached_sg_status_[i].effects_num = sg->effects_num.load();
      cached_sg_status_[i].mixer_sends = sg->mixer_fx_send_intensity_;

      // Cache FX status - try to get the effects lock
      if (sg->effects_mutex_.try_lock_shared()) {
        for (int j = 0; j < sg->effects_num; j++) {
          if (sg->effects_[j]) {
            cached_sg_status_[i].fx[j].status = sg->effects_[j]->Status();
            cached_sg_status_[i].fx[j].enabled = sg->effects_[j]->enabled_;
          }
        }
        sg->effects_mutex_.unlock_shared();
      }
    }
  }
  cached_sg_count_.store(count);

  sound_generators_mutex_.unlock_shared();
  cached_status_mutex_.unlock();
}

bool Mixer::DelSoundgen(int soundgen_num) {
  std::unique_lock<std::shared_mutex> lock(
      sound_generators_mutex_);  // Exclusive lock for write
  if (IsValidSoundgenNum(soundgen_num)) {
    printf("MIXR!! Deleting SOUND GEN %d\n", soundgen_num);
    sound_generators_[soundgen_num] = nullptr;
  }
  return true;
}

bool Mixer::IsValidSoundgenNum(int sg_num) {
  if (sg_num >= 0 && sg_num < sound_generators_idx_ &&
      sg_num < static_cast<int>(sound_generators_.size()) &&
      sound_generators_[sg_num])
    return true;

  return false;
}

bool Mixer::IsValidFx(int soundgen_num, int fx_num) {
  if (IsValidSoundgenNum(soundgen_num)) {
    const auto &sg = sound_generators_[soundgen_num];
    // Shared lock to safely read effects array
    std::shared_lock<std::shared_mutex> lock(sg->effects_mutex_);
    if (fx_num >= 0 && fx_num < sg->effects_num && sg->effects_[fx_num])
      return true;
  }
  return false;
}

void Mixer::PrintDxAlgos() {
  std::stringstream ss;
  ss << ANSI_COLOR_WHITE "DX Algos:\n";
  ss << "  0.    1.    2.      3.    4.     5.        6.        7.\n\n";
  ss << "  4\n";
  ss << "  |\n";
  ss << "  3     3 4   3       4\n";
  ss << "  |     \\ |   |       |\n";
  ss << "  2       2   2 4   2 3   2  4      4            4\n";
  ss << "  |       |   |/    |/    |  |    / | \\          |\n";
  ss << "  1       1   1     1     1__3   1__2__3   1__2__3   1__2__3__4\n";
  ss << ANSI_COLOR_RESET;
  repl_queue.push(ss.str());
}
void Mixer::PrintTimingInfo() {
  const mixer_timing_info *info = &timing_info;
  printf("TIMING INFO!\n");
  printf("============\n");
  printf("FRAMES per midi tick:%f\n", info->frames_per_midi_tick);
  printf("MS per MIDI tick:%f\n", info->ms_per_midi_tick);
  printf("TIME of next MIDI tick:%f\n", info->time_of_next_midi_tick);
  printf("SIXTEENTH NOTE tick:%d\n", info->sixteenth_note_tick);
  printf("MIDI tick:%d\n", info->midi_tick);
  printf("CUR SAMPLE:%d\n", info->cur_sample);
  printf("Loop_len_in_ticks:%f\n", info->loop_len_in_ticks);
  printf("Has_started:%d\n", info->has_started);
  printf("Start of loop:%d\n", info->is_start_of_loop);
  printf("Is midi_tick:%d\n", info->is_midi_tick);
}

// called from Process or Repl thread
void Mixer::ScheduleAction(int when, Action item) {
  std::lock_guard<std::mutex> lock(scheduled_actions_mutex_);
  scheduled_actions_.insert(std::make_pair(timing_info.midi_tick + when, item));
}

void Mixer::RunScheduledActions() {
  int now = timing_info.midi_tick;
  if (scheduled_actions_mutex_.try_lock()) {
    for (auto it = scheduled_actions_.begin();
         it != scheduled_actions_.end();) {
      if (now >= it->first) {
        running_actions_.push_back(it->second);
        scheduled_actions_.erase(it++);
      } else {
        ++it;
      }
    }
    scheduled_actions_mutex_.unlock();
  }

  for (auto &a : running_actions_) {
    a.Run();
  }

  std::erase_if(running_actions_, [](Action a) { return !a.IsActive(); });
}

double Mixer::GetHzPerBar() {
  double hz_per_beat = (60. / bpm);
  return hz_per_beat / 4;
}

double Mixer::GetHzPerTimingUnit(unsigned int timing_unit) {
  double return_val = 0;
  double hz_per_beat = (60. / bpm);
  if (timing_unit == Quantize::Q2) return_val = hz_per_beat / 2.;
  if (timing_unit == Quantize::Q4)
    return_val = hz_per_beat;
  else if (timing_unit == Quantize::Q8)
    return_val = hz_per_beat * 2;
  else if (timing_unit == Quantize::Q16)
    return_val = hz_per_beat * 4;
  else if (timing_unit == Quantize::Q32)
    return_val = hz_per_beat * 8;

  return return_val;
}

int Mixer::GetTicksPerCycleUnit(unsigned int event_type) {
  int ticks = 0;
  switch (event_type) {
    case (TIME_START_OF_LOOP_TICK):
      ticks = timing_info.loop_len_in_ticks;
      break;
    case (TIME_MIDI_TICK):
      ticks = 1;
      break;
    case (TIME_QUARTER_TICK):
      ticks = PPQN;
      break;
    case (TIME_EIGHTH_TICK):
      ticks = PPQN / 2;
      break;
    case (TIME_SIXTEENTH_TICK):
      ticks = PPQN / 4;
      break;
    case (TIME_THIRTYSECOND_TICK):
      ticks = PPQN / 8;
      break;
  }
  return ticks;
}

void Mixer::PreviewAudio(std::unique_ptr<AudioActionItem> action) {
  if (action->buffer.size() > 0) {
    preview.filename = action->preview_filename;
    preview.audio_buffer_len = action->audio_buffer_details.buffer_length;
    preview.audio_buffer = std::move(action->buffer);
    preview.num_channels = action->audio_buffer_details.num_channels;
    preview.audio_buffer_read_idx = 0;
    preview.enabled = true;
  }
}

StereoVal PreviewBuffer::Generate() {
  StereoVal ret = {.0, .0};
  if (!enabled) return ret;

  if (audio_buffer_read_idx < static_cast<int>(audio_buffer.size())) {
    ret.left = audio_buffer[audio_buffer_read_idx];
    if (num_channels == 1)
      ret.right = ret.left;
    else
      ret.right = audio_buffer[audio_buffer_read_idx + 1];

    audio_buffer_read_idx += num_channels;
    if (audio_buffer_read_idx >= audio_buffer_len) {
      audio_buffer_read_idx = 0;
      enabled = false;
    }
  }

  return ret;
}

namespace {
// Parses a param value without throwing - this runs on the audio thread,
// where an exception would leave the mixer in a broken state.
bool ParseParamVal(const std::string &str, double &out) {
  const char *begin = str.c_str();
  char *end = nullptr;
  out = strtod(begin, &end);
  return end != begin;
}
}  // namespace

void Mixer::ProcessActionMessage(std::unique_ptr<AudioActionItem> action) {
  if (action->type == AudioAction::STATUS) {
    Ps(action->status_all);
  }
  if (action->type == AudioAction::MIDI_MAP)
    AddMidiMapping(action->mapped_id, action->mapped_param);
  else if (action->type == AudioAction::ENABLE_WEBSOCKET) {
    EnableWebSocket(action->general_val);
  } else if (action->type == AudioAction::WS_QUERY) {
    HandleWsQuery(*action);
  } else if (action->type == AudioAction::MIDI_MAP_SHOW)
    PrintMidiMappings();
  else if (action->type == AudioAction::MONITOR) {
    AddFileToMonitor(action->filepath);
  } else if (action->type == AudioAction::ADD) {
    if (action->sg) {
      AddSoundGenerator(std::move(action->sg));
    }
  } else if (action->type == AudioAction::ADD_FX) {
    if (IsValidSoundgenNum(action->soundgen_num)) {
      auto &sg = sound_generators_[action->soundgen_num];
      if (sg) {
        for (auto fx : action->fx) {
          sg->AddFx(fx);
        }
      }
    }
    audio_reply_queue.push(1);  // unblock add_fx() caller
  } else if (action->type == AudioAction::CLEAR_FX) {
    // soundgen_num -1 means every sound generator
    if (action->soundgen_num < 0) {
      for (int i = 0; i < sound_generators_idx_; i++) {
        if (sound_generators_[i]) sound_generators_[i]->ClearFx();
      }
    } else if (IsValidSoundgenNum(action->soundgen_num)) {
      auto &sg = sound_generators_[action->soundgen_num];
      if (sg) sg->ClearFx();
    }
    audio_reply_queue.push(1);  // unblock clear_fx() caller
  } else if (action->type == AudioAction::ADD_BUFFER) {
    if (IsValidSoundgenNum(action->soundgen_num)) {
      auto &sg = sound_generators_[action->soundgen_num];
      if (sg && (sg->type == LOOPER_TYPE || sg->type == WAVSYNTH_TYPE ||
                 sg->type == CLOUD_TYPE)) {
        sg->AddBuffer(std::move(action->fb));
      }
    }
  } else if (action->type == AudioAction::BPM) {
    UpdateBpm(action->new_bpm);
  } else if (action->type == AudioAction::NOW) {
    Now();
  } else if (action->type == AudioAction::VOLUME) {
    VolChange(action->new_volume);
  } else if (action->type == AudioAction::MIDI_NOTE_ON_DELAYED) {
    // Schedule note on via delayed_action_items_
    int anchor =
        (action->bar_anchor >= 0) ? action->bar_anchor : timing_info.midi_tick;
    int on_tick = anchor + action->note_start_time;
    auto note_on = std::make_unique<AudioActionItem>(AudioAction::MIDI_NOTE_ON);
    note_on->soundgen_num = action->soundgen_num;
    note_on->notes = action->notes;
    note_on->velocity = action->velocity;
    note_on->duration = 0;  // prevent recursive scheduling
    note_on->start_at = on_tick;
    delayed_action_items_.push_back(std::move(note_on));
    if (action->duration) {
      auto note_off =
          std::make_unique<AudioActionItem>(AudioAction::MIDI_NOTE_OFF);
      note_off->soundgen_num = action->soundgen_num;
      note_off->notes = action->notes;
      note_off->velocity = action->velocity;
      note_off->start_at = on_tick + action->duration;
      delayed_action_items_.push_back(std::move(note_off));
    }
  } else if (action->type == AudioAction::MIDI_NOTE_ON) {
    if (IsValidSoundgenNum(action->soundgen_num)) {
      auto &sg = sound_generators_[action->soundgen_num];
      for (auto midinum : action->notes) {
        midi_event event_on =
            new_midi_event(MIDI_ON, midinum, action->velocity);
        event_on.source = EXTERNAL_OSC;
        event_on.dur = action->duration;
        sg->NoteOn(event_on);
      }
      if (action->duration) {
        auto note_off =
            std::make_unique<AudioActionItem>(AudioAction::MIDI_NOTE_OFF);
        note_off->soundgen_num = action->soundgen_num;
        note_off->notes = action->notes;
        note_off->velocity = action->velocity;
        note_off->start_at = timing_info.midi_tick + action->duration;
        delayed_action_items_.push_back(std::move(note_off));
      }
    }
  } else if (action->type == AudioAction::MIDI_NOTE_OFF_DELAYED) {
    auto note_off =
        std::make_unique<AudioActionItem>(AudioAction::MIDI_NOTE_OFF);
    note_off->soundgen_num = action->soundgen_num;
    note_off->notes = action->notes;
    note_off->velocity = 0;
    note_off->start_at = timing_info.midi_tick + action->note_start_time;
    delayed_action_items_.push_back(std::move(note_off));
  } else if (action->type == AudioAction::MIDI_NOTE_OFF) {
    if (IsValidSoundgenNum(action->soundgen_num)) {
      auto &sg = sound_generators_[action->soundgen_num];
      for (auto midinum : action->notes) {
        midi_event event_off = new_midi_event(MIDI_OFF, midinum, 0);
        if (event_off.data1 == 0) {
          sg->AllNotesOff();
        } else {
          sg->NoteOff(event_off);
        }
      }
    }
  } else if (action->type == AudioAction::SOLO) {
    if (IsValidSoundgenNum(action->soundgen_num)) {
      soloed_sound_generator_idz.push_back(action->soundgen_num);
      // Fade out all generators not in the solo group
      for (int i = 0; i < sound_generators_idx_; i++) {
        bool is_soloed = std::find(soloed_sound_generator_idz.begin(),
                                   soloed_sound_generator_idz.end(),
                                   i) != soloed_sound_generator_idz.end();
        solo_gain_target_[i] = is_soloed ? 1.0 : 0.0;
      }
    }
  } else if (action->type == AudioAction::UNSOLO) {
    soloed_sound_generator_idz.clear();
    // Fade all generators back in
    for (int i = 0; i < sound_generators_idx_; i++) solo_gain_target_[i] = 1.0;
  } else if (action->type == AudioAction::STOP) {
    if (IsValidSoundgenNum(action->soundgen_num)) {
      auto &sg = sound_generators_[action->soundgen_num];
      // sg->AllNotesOff();
      sg->Stop();
    }
  } else if (action->type == AudioAction::MIXER_UPDATE) {
    double param_val = 0;
    if (!ParseParamVal(action->param_val, param_val)) {
      repl_queue.push("set mixer:" + action->param_name +
                      " - not a number: " + action->param_val);
      return;
    }
    if (action->param_name.rfind("comp:", 0) == 0) {
      std::string param = action->param_name.substr(5);
      if (!master_comp_.SetParam(param, param_val))
        repl_queue.push("set mixer:comp:" + param +
                        " - unknown param or out "
                        "of range (on, threshold -60..0, ratio 1..20, attack "
                        "0.1..100, release 10..2000, knee 0..24, makeup "
                        "0..24, mix 0..1)");
    } else if (action->mixer_fx_id != -1) {
      fx_[action->mixer_fx_id]->SetParam(action->param_name, param_val);
    } else if (action->is_xfader) {
      xfader_.Set(action->param_name, param_val);
    } else if (action->param_name == "global_reverb" ||
               action->param_name == "grev") {
      global_reverb_send_ = std::clamp(param_val, 0.0, 1.0);
    } else if (action->param_name == "global_delay" ||
               action->param_name == "gdly") {
      global_delay_send_ = std::clamp(param_val, 0.0, 1.0);
    } else if (action->param_name == "global_reverb_fb" ||
               action->param_name == "grvfb") {
      global_reverb_feedback_ = std::clamp(param_val, 0.0, 0.98);
    } else if (action->param_name == "global_delay_fb" ||
               action->param_name == "gdlfb") {
      global_delay_feedback_ = std::clamp(param_val, 0.0, 0.98);
    } else if (action->param_name == "global_eq" ||
               action->param_name == "geq") {
      global_eq_send_ = std::clamp(param_val, 0.0, 1.0);
    } else if (action->param_name == "global_eq_fb" ||
               action->param_name == "geqfb") {
      global_eq_feedback_ = std::clamp(param_val, 0.0, 0.98);
    }
  } else if (action->type == AudioAction::MIXER_FX_UPDATE) {
    for (const auto &soundgen_num : action->group_of_soundgens) {
      if (soundgen_num == -1) {
        // sentinel: clear this send for all generators
        int count = sound_generators_idx_.load();
        for (int k = 0; k < count; k++)
          if (sound_generators_[k])
            sound_generators_[k]->SetFxSend(action->mixer_fx_id, 0.0);
      } else if (IsValidSoundgenNum(soundgen_num)) {
        auto &sg = sound_generators_[soundgen_num];
        if (sg) sg->SetFxSend(action->mixer_fx_id, action->fx_intensity);
      }
    }
  } else if (action->type == AudioAction::MIXER_XFADE_ACTION) {
    if (action->xfade_direction == 0) {
      xfader_.Set("xpos", -1);
    }
    if (action->xfade_direction == 1) {
      xfader_.Set("xpos", 1);
    }
  } else if (action->type == AudioAction::MIXER_XFADE_ASSIGN) {
    for (const auto &soundgen_num : action->group_of_soundgens) {
      if (IsValidSoundgenNum(soundgen_num)) {
        std::cout << "Adding soundgen num:" << soundgen_num << std::endl;
        xfader_.Assign(action->xfade_channel, soundgen_num);
      }
    }
  } else if (action->type == AudioAction::MIXER_XFADE_CLEAR) {
    xfader_.Clear();
  } else if (action->type == AudioAction::UPDATE) {
    if (IsValidSoundgenNum(action->mixer_soundgen_idx)) {
      double param_val = 0;
      if (!ParseParamVal(action->param_val, param_val)) {
        repl_queue.push("set " + action->param_name +
                        " - not a number: " + action->param_val);
        return;
      }

      auto &sg = sound_generators_[action->mixer_soundgen_idx];
      if (!sg) {
        std::cerr << "WHOE NELLY! Naw SG! bailing out!\n";
        return;
      }
      if (action->param_name == "volume" || action->param_name == "vol")
        sg->SetVolume(param_val);
      else if (action->param_name == "pan")
        sg->SetPan(param_val);
      else if (action->buf_id != -1) {
        // set x:buf[N]:param — per-buffer params (looper, cloud)
        if (sg->type == LOOPER_TYPE || sg->type == CLOUD_TYPE)
          sg->SetSubParam(action->buf_id, action->param_name, param_val);
      } else {
        // first check if we're setting an FX param
        if (action->fx_id != -1) {
          int fx_num = action->fx_id;
          if (IsValidFx(action->mixer_soundgen_idx, fx_num)) {
            // Shared lock to safely access effects array (reading to call
            // SetParam)
            std::shared_lock<std::shared_mutex> lock(sg->effects_mutex_);
            auto f = sg->effects_[fx_num];
            if (action->param_name == "active")
              f->enabled_ = param_val;
            else
              f->SetParam(action->param_name, param_val);
          } else {
            // if is GranularLooper - which re-uses the fx_id slot.
            if (sg->type == LOOPER_TYPE) {
              sg->SetSubParam(fx_num, action->param_name, param_val);
            }
          }
        } else  // must be a SoundGenerator param
        {
          sg->SetParam(action->param_name, param_val);
        }
      }
    }
  } else if (action->type == AudioAction ::INFO) {
    if (IsValidSoundgenNum(action->mixer_soundgen_idx)) {
      auto &sg = sound_generators_[action->mixer_soundgen_idx];
      repl_queue.push(sg->Info());
    }
  } else if (action->type == AudioAction ::SAVE_PRESET ||
             action->type == AudioAction ::RAND_PRESET ||
             action->type == AudioAction ::LIST_PRESETS) {
    interpreter_sound_cmds::ParseSynthCmd(action->args);
  } else if (action->type == AudioAction::LOAD_PRESET) {
    interpreter_sound_cmds::SynthLoadPreset(
        action->args[0], action->preset_name, action->preset);
  } else if (action->type == AudioAction::SAVE_DRUM_PART ||
             action->type == AudioAction::LOAD_DRUM_PART) {
    interpreter_sound_cmds::DrumPartCmd(
        action->args[0], action->preset_name, action->part_name,
        action->type == AudioAction::SAVE_DRUM_PART);
  } else if (action->type == AudioAction::RAND) {
    auto *sg = sound_generators_[action->mixer_soundgen_idx].get();
    if (!sg) {
      // generator was removed before the action ran
    } else if (action->part_name.empty()) {
      sg->Randomize();
    } else if (auto *drums = dynamic_cast<SBAudio::DrumSynth *>(sg)) {
      drums->RandomizePart(action->part_name);
    } else {
      repl_queue.push("rand(gen, part) only works on the drum synth\n");
    }
  } else if (action->type == AudioAction::PREVIEW) {
    PreviewAudio(std::move(action));
  }
}

void Mixer::ResetMidiRecording() {
  recording_buffer_.assign(record_bars_, MultiEventMidiPattern{});
  pending_note_ons_.clear();
}

void Mixer::SetRecordBars(int bars) {
  if (bars < 1) bars = 1;
  if (bars > 32) bars = 32;
  record_bars_ = bars;
  ResetMidiRecording();
  repl_queue.push("MIDI record bars: " + std::to_string(bars) + "\n");
}

void Mixer::AssignSoundGeneratorToMidiController(int soundgen_id) {
  if (IsValidSoundgenNum(soundgen_id)) {
    std::cout << "MIDI Assign - " << soundgen_id << std::endl;
    midi_target = soundgen_id;
    // midi_targets.push_back(soundgen_id);
  }
}

void Mixer::RecordMidiToggle() {
  if (midi_recording) {
    if (IsValidSoundgenNum(midi_target))
      sound_generators_[midi_target]->AllNotesOff();
    pending_note_ons_.clear();
    repl_queue.push("MIDI REC off\n");
  } else {
    midi_loop_ = true;  // loop plays back previous takes while recording
    repl_queue.push("MIDI REC on  [ SPACE: toggle rec  ` / ESC: stop ]\n");
  }
  midi_recording = !midi_recording;
}

void Mixer::MidiLoopToggle() {
  midi_loop_ = !midi_loop_;
  if (!midi_loop_ && IsValidSoundgenNum(midi_target))
    sound_generators_[midi_target]->AllNotesOff();
  repl_queue.push(midi_loop_ ? "MIDI LOOP on  [ ` / ESC: stop ]\n"
                             : "MIDI LOOP off\n");
}

void Mixer::MidiStop() {
  midi_recording = false;
  midi_loop_ = false;
  pending_note_ons_.clear();
  if (IsValidSoundgenNum(midi_target))
    sound_generators_[midi_target]->AllNotesOff();
  repl_queue.push("MIDI stop\n");
}

void Mixer::PrintMidiToggle() {
  midi_print = 1 - midi_print;
}

void Mixer::HandleMidiControlMessage(int data1, int data2) {
  if (midi_mapped_controls_.count(data1)) {
    auto param = midi_mapped_controls_[data1];
    const auto &[lo, hi] = GetBoundaries(param);
    auto val = scaleybum(0, 127, lo, hi, data2);
    std::stringstream ss;
    ss << "set " << param << " " << val;
    eval_command_queue.try_push(ss.str());
  }
}

void Mixer::CheckForExternalMidiEvents() {
  if (!have_midi_controller) return;

  int total_ticks = record_bars_ * PPBAR;
  int pos =
      timing_info.midi_tick % total_ticks;  // position in multi-bar buffer
  int cur_bar = pos / PPBAR;
  int tic = pos % PPBAR;

  PmEvent msg[32];
  if (Pm_Poll(midi_stream)) {
    int cnt = Pm_Read(midi_stream, msg, 32);
    for (int i = 0; i < cnt; i++) {
      int status = Pm_MessageStatus(msg[i].message);
      int data1 = Pm_MessageData1(msg[i].message);
      int data2 = Pm_MessageData2(msg[i].message);

      midi_event ev = new_midi_event(status, data1, data2);
      ev.original_tick = timing_info.midi_tick;

      if (midi_recording) {
        if (status == MIDI_ON) {
          pending_note_ons_[data1] = pos;  // absolute position in multi-bar
          recording_buffer_[cur_bar][tic].push_back(ev);
        } else if (status == MIDI_OFF) {
          auto it = pending_note_ons_.find(data1);
          if (it != pending_note_ons_.end()) {
            int on_pos = it->second;
            int on_bar = on_pos / PPBAR;
            int on_tic = on_pos % PPBAR;
            int dur = (pos - on_pos + total_ticks) % total_ticks;
            if (dur == 0) dur = 1;
            for (auto &recorded_ev : recording_buffer_[on_bar][on_tic]) {
              if (recorded_ev.event_type == MIDI_ON &&
                  recorded_ev.data1 == data1) {
                recorded_ev.dur = dur;
                break;
              }
            }
            pending_note_ons_.erase(it);
          }
          // MIDI_OFF not stored; reconstructed from dur on playback
        }
      }

      if (midi_print) {
        std::cout << (timing_info.sixteenth_note_tick % 16) << " - MIDI -- "
                  << status << " " << data1 << " " << data2 << std::endl;
      }

      // Live routing to synth (always, regardless of record state)
      if (IsValidSoundgenNum(midi_target)) {
        if (status == MIDI_ON || status == MIDI_OFF) {
          sound_generators_[midi_target]->ParseMidiEvent(ev, timing_info);
        } else if (status == MIDI_CONTROL) {
          HandleMidiControlMessage(data1, data2);
        }
      }
    }
  }
}

void Mixer::PlaybackMidiLoopTick() {
  if (!IsValidSoundgenNum(midi_target)) return;
  int pos = timing_info.midi_tick % (record_bars_ * PPBAR);
  int cur_bar = pos / PPBAR;
  int tic = pos % PPBAR;
  auto &sg = sound_generators_[midi_target];
  for (const auto &ev : recording_buffer_[cur_bar][tic]) {
    if (ev.event_type == MIDI_ON || ev.event_type == MIDI_OFF) {
      sg->ParseMidiEvent(ev, timing_info);
      if (ev.event_type == MIDI_ON && ev.dur > 0) {
        auto note_off = new_midi_event(MIDI_OFF, ev.data1, 0);
        auto action =
            std::make_unique<AudioActionItem>(AudioAction::RECORDED_MIDI_EVENT);
        action->event = note_off;
        action->mixer_soundgen_idx = midi_target;
        action->start_at = timing_info.midi_tick + ev.dur;
        delayed_action_items_.push_back(std::move(action));
      }
    }
  }
}

void Mixer::SetStatusLog(const std::string &text) {
  // Keep it to one line: newlines/tabs/control chars would break the bar.
  std::string clean;
  clean.reserve(text.size());
  for (unsigned char c : text) clean += (c < 0x20 || c == 0x7f) ? ' ' : c;
  std::lock_guard<std::mutex> lock(status_log_mutex_);
  status_log_ = std::move(clean);
}

namespace {
// Terminal columns of a UTF-8 string (counts code points, not bytes).
int Utf8Cols(const std::string &s) {
  int cols = 0;
  for (unsigned char c : s)
    if ((c & 0xC0) != 0x80) cols++;
  return cols;
}

// First `cols` code points of a UTF-8 string.
std::string Utf8Prefix(const std::string &s, int cols) {
  size_t i = 0;
  for (; i < s.size(); i++) {
    if (((unsigned char)s[i] & 0xC0) != 0x80 && cols-- == 0) break;
  }
  return s.substr(0, i);
}
}  // namespace

void Mixer::EmitTimingDisplay() {
  int step = timing_info.sixteenth_note_tick % 16;        // 0..15 within bar
  int beat = (timing_info.midi_tick % PPBAR) / PPQN + 1;  // 1..4
  int sub = (step % 4) + 1;  // 1..4 sixteenth within beat
  int cur_bar = (timing_info.midi_tick % (record_bars_ * PPBAR)) / PPBAR + 1;

  // ── Measure visible widths (terminal columns, not UTF-8 bytes) ──────────
  // Total line width is fixed at 80 cols:
  //   "[ " (2) | info+colons | timing | " ]" (2) = 80
  // kRightWidth covers " ]" = 2, plus the "  " before the step display = 4
  constexpr int kLineWidth = 80;
  constexpr int kBracketWidth = 4;  // "[ " left + " ]" right
  constexpr int kRightWidth = 2;    // " ]"
  constexpr int kInfoVis = 34;      // "vol:X.XX midi:off ws:off cpu:XX%  "

  char bpm_buf[16];
  snprintf(bpm_buf, sizeof(bpm_buf), "%.1f",
           static_cast<double>(timing_info.bpm));

  // Position string (all ASCII, so size() == visible cols)
  std::string pos_str;
  if (record_bars_ > 1)
    pos_str =
        std::to_string(cur_bar) + "/" + std::to_string(record_bars_) + " ";
  pos_str += std::to_string(beat) + "." + std::to_string(sub);

  // "140.0 BPM  2.3  [################]" — block chars are 1 terminal col each
  int timing_vis = (int)strlen(bpm_buf) + 4  // "140.0 BPM"
                   + 2                       // "  "
                   + (int)pos_str.size()     // "2.3" or "2/4 3.2"
                   + 3 + 16 + 1;             // "  [" + 16 steps + "]"
  // ⏺ (U+23FA) and ▶ (U+25B6) are each 3 UTF-8 bytes but 1 terminal col
  // Flash dot: on for first half-beat, off for second half-beat
  bool rec_dot_on = midi_recording && (step % 8 < 4);
  if (midi_recording)
    timing_vis += 5;  // " ⏺REC"  → 1+1+3 = 5 cols (always reserve)
  if (midi_loop_) timing_vis += 6;  // " ▶LOOP" → 1+1+4 = 6 cols

  // log() text goes after the step bar. It uses up the ':' fill first,
  // then grows the line up to the terminal width, then gets cut with '…'.
  if (status_log_mutex_.try_lock()) {
    status_log_cache_ = status_log_;
    status_log_mutex_.unlock();
  }
  std::string log_text = status_log_cache_;
  int log_vis = 0;
  if (!log_text.empty()) {
    int cols = term_cols_.load(std::memory_order_relaxed);
    int max_line = cols > kLineWidth ? cols - 1 : kLineWidth - 1;
    int room = max_line - (kBracketWidth + kRightWidth + kInfoVis + timing_vis +
                           2);  // 2 = "  " before the log
    if (room < 1) {
      log_text.clear();
    } else if (Utf8Cols(log_text) > room) {
      log_text = Utf8Prefix(log_text, room - 1) + "…";
    }
    if (!log_text.empty()) log_vis = 2 + Utf8Cols(log_text);
  }

  int left_fill =
      kLineWidth - kBracketWidth - kRightWidth - timing_vis - log_vis;
  if (left_fill < 1) left_fill = 1;

  // term_rows_ is set once at startup by cmdloop; we just read it here.
  int status_row = (term_rows_ > 1) ? term_rows_ : 24;

  // ── Build output ─────────────────────────────────────────────────────────
  std::stringstream ss;
  ss << "\033[s"                         // save cursor position only
     << "\033[" << status_row << ";1H";  // move to fixed bottom row

  ss << COOL_COLOR_GREEN << "[ " << ANSI_COLOR_RESET;

  // Left: info prefix then colon-fill to the BPM field
  // "vol:X.XX midi:off ws:off cpu:XX%  " = 34 visible cols (all ASCII)
  char vol_buf[12];
  snprintf(vol_buf, sizeof(vol_buf), "%.2f", static_cast<double>(volume));
  float cpu = dsp_load_.load(std::memory_order_relaxed);
  char cpu_buf[8];
  snprintf(cpu_buf, sizeof(cpu_buf), "%2.0f%%", static_cast<double>(cpu));
  int colon_fill = left_fill - kInfoVis;
  if (colon_fill < 0) colon_fill = 0;

  const char *cpu_color = cpu > 75.0f   ? ANSI_COLOR_RED
                          : cpu > 50.0f ? COOL_COLOR_YELLOW
                                        : ANSI_COLOR_WHITE;
  ss << COOL_COLOR_ORANGE << "vol:" << ANSI_COLOR_WHITE << vol_buf
     << COOL_COLOR_ORANGE
     << " midi:" << (have_midi_controller ? COOL_COLOR_GREEN : ANSI_COLOR_WHITE)
     << (have_midi_controller ? "on " : "off") << COOL_COLOR_ORANGE
     << " ws:" << (websocket_enabled_ ? COOL_COLOR_GREEN : ANSI_COLOR_WHITE)
     << (websocket_enabled_ ? "on " : "off") << COOL_COLOR_ORANGE
     << " cpu:" << cpu_color << cpu_buf << " " << COOL_COLOR_GREEN;
  for (int i = 0; i < colon_fill; i++) ss << ':';
  ss << ANSI_COLOR_RESET;

  // BPM (blue)
  ss << COOL_COLOR_BLUE << bpm_buf << " BPM" << ANSI_COLOR_RESET << "  ";

  // Position (cyan)
  ss << ANSI_COLOR_CYAN << pos_str << ANSI_COLOR_RESET << "  ";

  // 16-step bar progress
  ss << "[";
  for (int i = 0; i < 16; i++) {
    if (i < step)
      ss << COOL_COLOR_GREEN << "█";
    else if (i == step)
      ss << COOL_COLOR_YELLOW << "▌";
    else
      ss << ANSI_COLOR_WHITE << "░";
  }
  ss << ANSI_COLOR_RESET << "]";

  // Transport status
  if (midi_recording) {
    if (rec_dot_on)
      ss << ANSI_COLOR_RED << " ⏺REC" << ANSI_COLOR_RESET;
    else
      ss << "     ";  // 5 spaces — holds layout width when dot is off
  }
  if (midi_loop_) ss << COOL_COLOR_GREEN << " ▶LOOP" << ANSI_COLOR_RESET;

  if (!log_text.empty())
    ss << "  " << COOL_COLOR_PINK2 << log_text << ANSI_COLOR_RESET;

  // Right: " ]" then clear to EOL and restore cursor (position only)
  ss << " " << COOL_COLOR_GREEN << "]" << ANSI_COLOR_RESET << "\033[K\033[u";

  repl_queue.push(ss.str());
}

void Mixer::QuantizeMidiRecording(int subdivisions) {
  int grid = PPBAR / subdivisions;
  if (grid <= 0) return;
  for (auto &bar : recording_buffer_) {
    MultiEventMidiPattern quantized{};
    for (int i = 0; i < PPBAR; i++) {
      for (auto &ev : bar[i]) {
        int q_tick = ((i + grid / 2) / grid) * grid % PPBAR;
        quantized[q_tick].push_back(ev);
      }
    }
    bar = quantized;
  }
}

void Mixer::CheckForAudioActionQueueMessages() {
  while (auto opt_action = audio_queue.try_pop()) {
    auto &action = opt_action.value();
    if (action->delayed_by > 0) {
      action->start_at = timing_info.midi_tick + action->delayed_by;
      action->delayed_by = 0;
      delayed_action_items_.push_back(std::move(action));
    } else {
      ProcessActionMessage(std::move(action));
    }
  }
}

void Mixer::AddFileToMonitor(std::string filepath) {
  // Check if already monitoring this file
  for (const auto &f : file_monitors) {
    if (f.function_file_filepath == filepath) {
      return;  // Already monitoring
    }
  }
  file_monitors.push_back(
      file_monitor{.function_file_filepath = filepath,
                   .function_file_filepath_last_write_time = {},
                   .initialized = false});
}

void Mixer::CheckForDelayedEvents() {
  std::vector<std::unique_ptr<AudioActionItem>> delayed_buffer;
  // Due actions are taken out of the queue first and run after the loop:
  // ProcessActionMessage can add to delayed_action_items_ (which would
  // invalidate `dit`), and nothing must be left behind as a null entry.
  std::vector<std::unique_ptr<AudioActionItem>> due;
  auto dit = delayed_action_items_.begin();
  while (dit != delayed_action_items_.end()) {
    if ((*dit)->start_at == (timing_info.midi_tick % PPBAR)) {
      if ((*dit)->event.event_type == MIDI_CONTROL) {
        HandleMidiControlMessage((*dit)->event.data1, (*dit)->event.data2);
      } else if (IsValidSoundgenNum((*dit)->mixer_soundgen_idx)) {
        auto &sg = sound_generators_[(*dit)->mixer_soundgen_idx];
        sg->ParseMidiEvent((*dit)->event, timing_info);
        if ((*dit)->event.event_type == MIDI_ON && (*dit)->event.dur > 0) {
          auto note_off = new_midi_event(MIDI_OFF, (*dit)->event.data1, 0);
          auto action = std::make_unique<AudioActionItem>(
              AudioAction::RECORDED_MIDI_EVENT);
          action->event = note_off;
          action->mixer_soundgen_idx = (*dit)->mixer_soundgen_idx;
          action->start_at = timing_info.midi_tick + (*dit)->event.dur;
          delayed_buffer.push_back(std::move(action));
        }
      }
      dit = delayed_action_items_.erase(dit);
    } else if ((*dit)->start_at <= timing_info.midi_tick) {
      if ((*dit)->type == RECORDED_MIDI_EVENT) {
        if (IsValidSoundgenNum((*dit)->mixer_soundgen_idx)) {
          auto &sg = sound_generators_[(*dit)->mixer_soundgen_idx];
          sg->ParseMidiEvent((*dit)->event, timing_info);
        }
      } else {
        due.push_back(std::move(*dit));
      }
      // `erase()` invalidates the iterator, use returned iterator
      dit = delayed_action_items_.erase(dit);
    } else {
      ++dit;
    }
  }
  for (auto &d : delayed_buffer) {
    delayed_action_items_.push_back(std::move(d));
  }
  for (auto &action : due) {
    ProcessActionMessage(std::move(action));
  }
}

void Mixer::PrintRecordingBuffer() {
  for (int b = 0; b < record_bars_; b++) {
    std::cout << "--- bar " << (b + 1) << " ---\n";
    PrintMultiMidi(recording_buffer_[b]);
  }
}
void Mixer::AddMidiMapping(int id, std::string param) {
  midi_mapped_controls_[id] = param;
}

void Mixer::ResetMidiMappings() {
  midi_mapped_controls_.clear();
}
void Mixer::PrintMidiMappings() {
  for (const auto &[id, param] : midi_mapped_controls_) {
    std::cout << "ID:" << id << " // Param:" << param << std::endl;
  }
}

std::vector<StereoVal> Mixer::SnapshotVals(int src, size_t n) {
  if (src < 0 || src > kMixSource) return {};
  n = std::min(n, kViewFftSize);

  std::lock_guard<std::mutex> lock(snapshot_caller_mutex_);
  snapshot_ready_.store(false, std::memory_order_relaxed);
  snapshot_len_.store(n, std::memory_order_relaxed);
  snapshot_request_sg_.store(src, std::memory_order_release);

  auto deadline =
      std::chrono::steady_clock::now() + std::chrono::milliseconds(200);
  while (!snapshot_ready_.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() > deadline) {
      // Cancel, unless the audio thread already picked the request up.
      int expected = src;
      if (snapshot_request_sg_.compare_exchange_strong(expected, -1)) {
        return {};  // audio isn't running
      }
      // It's mid-copy: keep waiting, it will finish shortly.
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return std::vector<StereoVal>(snapshot_.begin(), snapshot_.begin() + n);
}

std::vector<double> Mixer::Spectrum(int src, size_t fft_size) {
  auto samples = SnapshotVals(src, fft_size);
  if (samples.empty()) return {};

  const size_t N = samples.size();
  std::vector<std::complex<double>> frame(N);
  for (size_t n = 0; n < N; n++) {
    double mono = 0.5 * (samples[n].left + samples[n].right);
    double hann = 0.5 - 0.5 * std::cos(2.0 * M_PI * n / N);
    frame[n] = {mono * hann, 0.0};
  }
  FFT(frame);

  // A Hann-windowed sine of amplitude 1 peaks at N/4, so scale by that to
  // make 0 dB = full scale.
  const double full_scale = N / 4.0;
  std::vector<double> mags(N / 2 + 1);
  for (size_t k = 0; k < mags.size(); k++) {
    mags[k] = 20.0 * std::log10(std::abs(frame[k]) / full_scale + 1e-9);
  }
  return mags;
}

std::string Mixer::WebsocketStatus() {
  size_t clients = websocket_server_ ? websocket_server_->numConnections() : 0;
  std::ostringstream ss;
  ss << "websocket port 8080: audio stream "
     << (websocket_enabled_ ? "on" : "off") << ", " << clients << " client"
     << (clients == 1 ? "" : "s") << " connected";
  return ss.str();
}

namespace {
const char *SoundGenTypeName(int type) {
  switch (type) {
    case SUBSYNTH_TYPE:
      return "subsynth";
    case FMSYNTH_TYPE:
      return "fmsynth";
    case LOOPER_TYPE:
      return "looper";
    case DRUMSAMPLER_TYPE:
      return "sample";
    case DRUMSYNTH_TYPE:
      return "drumsynth";
    case WAVSYNTH_TYPE:
      return "wavsynth";
    case IMAGESOUNDER_TYPE:
      return "imagesounder";
    case CLOUD_TYPE:
      return "cloud";
    default:
      return "unknown";
  }
}
}  // namespace

void Mixer::HandleWsQuery(const AudioActionItem &action) {
  if (!websocket_server_ || websocket_server_->numConnections() == 0) return;
  std::ostringstream js;
  if (action.ws_query == "list") {
    // Names live in the interpreter's environment (read here the same way
    // the status display does).
    std::map<int, std::string> names;
    if (global_env) names = global_env->GetSoundGeneratorsById();
    js << "{\"type\":\"gens\",\"gens\":[";
    bool first = true;
    for (int i = 0; i < sound_generators_idx_; i++) {
      auto &sg = sound_generators_[i];
      if (!sg) continue;
      auto it = names.find(i);
      std::string name =
          it != names.end() ? it->second : "s" + std::to_string(i);
      js << (first ? "" : ",") << "{\"id\":" << i << ",\"name\":\"" << name
         << "\",\"gen_type\":\"" << SoundGenTypeName(sg->type)
         << "\",\"active\":" << (sg->active ? "true" : "false") << "}";
      first = false;
    }
    js << "]}";
  } else if (action.ws_query == "state") {
    if (!IsValidSoundgenNum(action.soundgen_num)) {
      js << "{\"type\":\"state\",\"id\":" << action.soundgen_num
         << ",\"error\":\"no such generator\"}";
    } else {
      auto &sg = sound_generators_[action.soundgen_num];
      js << "{\"type\":\"state\",\"id\":" << action.soundgen_num
         << ",\"gen_type\":\"" << SoundGenTypeName(sg->type)
         << "\",\"state\":" << sg->StateJson(action.ws_waveform) << "}";
    }
  } else {
    return;
  }
  websocket_server_->sendText(js.str());
}

void Mixer::BroadcastSpectrum(int sg_num, const std::vector<double> &bands) {
  if (!websocket_server_ || websocket_server_->numConnections() == 0) return;

  std::string name = "sg" + std::to_string(sg_num);
  if (global_env) {
    auto by_id = global_env->GetSoundGeneratorsById();
    auto it = by_id.find(sg_num);
    if (it != by_id.end()) name = it->second;
  }

  // {"type":"spectrum","gen":"dx","id":4,"bands":[...],"band_hz":[[lo,hi],...]}
  // band_hz is each band's frequency range, matching how the bands were built.
  const int last_bin = static_cast<int>(kFftSize / 2);
  const double hz_per_bin = static_cast<double>(SAMPLE_RATE) / kFftSize;
  auto ranges = BandBinRanges(last_bin, static_cast<int>(bands.size()));

  std::ostringstream js;
  js << std::fixed << std::setprecision(3);
  js << "{\"type\":\"spectrum\",\"gen\":\"" << name << "\",\"id\":" << sg_num
     << ",\"bands\":[";
  for (size_t i = 0; i < bands.size(); i++) js << (i ? "," : "") << bands[i];
  js << std::setprecision(0) << "],\"band_hz\":[";
  for (size_t i = 0; i < ranges.size(); i++) {
    js << (i ? "," : "") << "[" << ranges[i].first * hz_per_bin << ","
       << ranges[i].second * hz_per_bin << "]";
  }
  js << "]}";
  websocket_server_->sendText(js.str());
}

std::vector<double> Mixer::SpectrumBands(int sg_num, int num_bands) {
  auto bins_db = Spectrum(sg_num);
  if (bins_db.empty()) return std::vector<double>(std::max(0, num_bands), 0.0);
  return CondenseToBands(bins_db, num_bands);
}

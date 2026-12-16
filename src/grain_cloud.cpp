#include "grain_cloud.h"

#include <utils.h>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "defjams.h"

namespace SBAudio {

namespace {

constexpr double kOutRampPerSample = 1.0 / (0.01 * SAMPLE_RATE);  // 10 ms
const char* kArpNames[] = {"played", "up", "down", "random"};
const char* kLfoShapeNames[] = {"sine", "tri", "saw"};
const char* kXmodeNames[] = {"mix", "scatter"};

std::string BaseName(const std::string& path) {
  size_t sep = path.rfind('/');
  return sep == std::string::npos ? path : path.substr(sep + 1);
}

double Clamp(double v, double lo, double hi) {
  return std::max(lo, std::min(hi, v));
}

}  // namespace

GrainCloud::GrainCloud(std::string filename) {
  sources_[0].fb = std::make_unique<FileBuffer>(filename);
  num_sources_ = 1;
  Init();
}

GrainCloud::GrainCloud(std::unique_ptr<FileBuffer> fb) {
  sources_[0].fb = std::move(fb);
  num_sources_ = 1;
  Init();
}

void GrainCloud::AddBuffer(std::unique_ptr<FileBuffer> fb) {
  if (num_sources_ >= kMaxSources) {
    std::cerr << "cloud: already holds " << kMaxSources
              << " samples, ignoring add_buf\n";
    return;
  }
  Source& src = sources_[num_sources_];
  src = Source{};
  src.fb = std::move(fb);
  // Start where sample 0's playhead is set, so `set c:pos` before add_buf
  // means the same thing for both.
  src.pos = sources_[0].pos;
  src.scan = sources_[0].scan;
  src.playhead_frames = src.pos * Frames(src);
  num_sources_++;
}

int GrainCloud::Frames(const Source& src) {
  if (!src.fb) return 0;
  const auto* buf = src.fb->GetAudioBuffer();
  if (!buf || buf->empty()) return 0;
  return (int)buf->size() / std::max(1, src.fb->num_channels_);
}

bool GrainCloud::SetSourceParam(Source& src, const std::string& name,
                                double val) {
  if (name == "pos" || name == "idx") {
    src.pos = Clamp(val, 0.0, 100.0) / 100.0;
    src.playhead_frames = src.pos * Frames(src);
  } else if (name == "scan") {
    src.scan = Clamp(val, -8.0, 8.0);
  } else if (name == "tune") {
    src.tune = Clamp(val, -48.0, 48.0);
  } else if (name == "gain" || name == "distortion" || name == "distort") {
    if (src.fb) src.fb->SetParam(name, val);
  } else {
    return false;
  }
  return true;
}

void GrainCloud::SetSubParam(int id, std::string name, double val) {
  if (id >= 0 && id < num_sources_) SetSourceParam(sources_[id], name, val);
}

void GrainCloud::Init() {
  type = CLOUD_TYPE;
  active = true;
  engine_.SetEnvShape(1);  // Hann: smoothest for clouds
  engine_.SetGrainDurationFrames(grain_ms_ * SAMPLE_RATE / 1000.0);
}

// ── notes ─────────────────────────────────────────────────────────────────

double GrainCloud::NoteLevel(const Note& n, int64_t now) const {
  if (n.off_sample < 0) {
    double att = attack_ms_ * SAMPLE_RATE / 1000.0;
    if (att <= 0) return 1.0;
    return Clamp((double)(now - n.on_sample) / att, 0.0, 1.0);
  }
  double rel = release_ms_ * SAMPLE_RATE / 1000.0;
  if (rel <= 0) return 0.0;
  return n.level_at_off *
         Clamp(1.0 - (double)(now - n.off_sample) / rel, 0.0, 1.0);
}

void GrainCloud::ReleaseNote(Note& n, int64_t now) {
  if (n.off_sample >= 0) return;
  n.level_at_off = NoteLevel(n, now);
  n.off_sample = now;
}

void GrainCloud::NoteOn(midi_event ev) {
  const int64_t now = last_cur_sample_;
  const double vel = Clamp(ev.data2 / 127.0, 0.0, 1.0);

  // Retrigger: a note already in the list keeps its place in the order.
  Note* slot = nullptr;
  for (auto& n : notes_) {
    if (n.used && n.midi == ev.data1) {
      slot = &n;
      break;
    }
  }
  if (!slot) {
    for (auto& n : notes_) {
      if (!n.used) {
        slot = &n;
        break;
      }
    }
    if (!slot) {  // full: replace the oldest
      slot = &notes_[0];
      for (auto& n : notes_)
        if (n.order < slot->order) slot = &n;
    }
    slot->order = note_counter_++;
  }
  bool was_silent = NumSoundingNotes() == 0;
  slot->used = true;
  slot->key_down = true;
  slot->midi = ev.data1;
  slot->velocity = vel;
  slot->on_sample = now;
  slot->off_sample = -1;
  slot->level_at_off = 0.0;
  // In free mode the first note fires straight away, not up to one grain
  // period later. Synced firing waits for the grid.
  if (was_silent) fire_now_ = true;
}

void GrainCloud::NoteOff(midi_event ev) {
  for (auto& n : notes_) {
    if (n.used && n.midi == ev.data1 && n.key_down) {
      n.key_down = false;
      if (!hold_) ReleaseNote(n, last_cur_sample_);
    }
  }
}

void GrainCloud::AllNotesOff() {
  for (auto& n : notes_) {
    if (!n.used) continue;
    n.key_down = false;
    ReleaseNote(n, last_cur_sample_);
  }
}

void GrainCloud::ReleaseUnheldNotes() {
  for (auto& n : notes_)
    if (n.used && !n.key_down) ReleaseNote(n, last_cur_sample_);
}

void GrainCloud::ReapFinishedNotes(int64_t now) {
  for (auto& n : notes_)
    if (n.used && n.off_sample >= 0 && NoteLevel(n, now) <= 0.0) n.used = false;
}

int GrainCloud::NumSoundingNotes() const {
  int count = 0;
  for (const auto& n : notes_)
    if (n.used) count++;
  return count;
}

// ── audio ─────────────────────────────────────────────────────────────────

double GrainCloud::LfoValue() const {
  switch (lfo_shape_) {
    case 1:  // triangle
      return lfo_phase_ < 0.5 ? (4.0 * lfo_phase_ - 1.0)
                              : (3.0 - 4.0 * lfo_phase_);
    case 2:  // saw (rising)
      return 2.0 * lfo_phase_ - 1.0;
    default:
      return std::sin(2.0 * M_PI * lfo_phase_);
  }
}

void GrainCloud::LaunchFromSource(int idx, double semis, double gain,
                                  int64_t now) {
  Source& src = sources_[idx];
  const int frames = Frames(src);
  if (frames <= 0) return;
  std::vector<double>* buf = src.fb->GetAudioBuffer();
  const int channels = std::max(1, src.fb->num_channels_);

  // Where it starts: this sample's playhead + LFO offset.
  double frame = src.playhead_frames;
  if (lfo_depth_ > 0.0) frame += LfoValue() * lfo_depth_ / 100.0 * frames;
  frame = std::fmod(frame, (double)frames);
  if (frame < 0) frame += frames;
  int read_idx = (int)frame * channels;

  double ratio = pitch_ * std::pow(2.0, (semis + src.tune) / 12.0);
  last_pitch_ratio_ = ratio;
  last_read_idx_ = read_idx;
  last_source_ = idx;
  if (engine_.LaunchGrain(read_idx, buf, channels, ratio, (int)now, false, 0,
                          gain * src.fb->gain_, src.fb->distortion_))
    grains_launched_++;
  else
    grains_skipped_++;
}

void GrainCloud::FireGrain(int64_t now) {
  // Pick the pitch for this grain: step through the sounding notes.
  std::array<const Note*, kMaxNotes> live{};
  int num_live = 0;
  for (const auto& n : notes_)
    if (n.used) live[num_live++] = &n;

  double semis = 0.0;
  double gain = 1.0;
  if (num_live > 0) {
    auto first = live.begin();
    auto last = live.begin() + num_live;
    if (arp_ == 1)
      std::sort(first, last,
                [](const Note* a, const Note* b) { return a->midi < b->midi; });
    else if (arp_ == 2)
      std::sort(first, last,
                [](const Note* a, const Note* b) { return a->midi > b->midi; });
    else
      std::sort(first, last, [](const Note* a, const Note* b) {
        return a->order < b->order;
      });
    int pick = (arp_ == 3) ? rand() % num_live : (int)(arp_step_ % num_live);
    arp_step_++;
    const Note* n = live[pick];
    semis = n->midi - root_;
    // A grain's gain is fixed at launch, so judge the note envelope at the
    // grain's middle: otherwise the first grain after NoteOn lands at ~0.
    int64_t mid = now + engine_.grain_duration_frames() / 2;
    gain = n->velocity * NoteLevel(*n, mid);
    if (gain <= 0.0) return;
  } else if (!drone_) {
    return;
  }

  if (num_sources_ < 2) {
    LaunchFromSource(0, semis, gain, now);
  } else if (xmode_ == 1) {
    // scatter: each grain comes from one sample, weighted by xfade
    int idx = ((double)rand() / ((double)RAND_MAX + 1.0)) < xfade_ ? 1 : 0;
    LaunchFromSource(idx, semis, gain, now);
  } else {
    // mix: a grain from each sample, constant-power crossfade
    double g0 = std::cos(xfade_ * M_PI * 0.5);
    double g1 = std::sin(xfade_ * M_PI * 0.5);
    if (g0 > 1e-3) LaunchFromSource(0, semis, gain * g0, now);
    if (g1 > 1e-3) LaunchFromSource(1, semis, gain * g1, now);
  }
}

StereoVal GrainCloud::GenNext(mixer_timing_info tinfo) {
  const int64_t now = tinfo.cur_sample;
  last_cur_sample_ = now;
  if (tinfo.bpm > 0) bpm_ = tinfo.bpm;

  // Smooth start/stop.
  if (out_gain_ != out_gain_target_) {
    double diff = out_gain_target_ - out_gain_;
    double step = std::min(std::abs(diff), kOutRampPerSample);
    out_gain_ += diff > 0 ? step : -step;
    if (out_gain_ <= 0.0 && out_gain_target_ <= 0.0) active = false;
  }
  if (!active) return {0., 0.};

  // Advance each sample's playhead, and the LFO.
  for (int i = 0; i < num_sources_; i++) {
    Source& src = sources_[i];
    if (src.scan == 0.0) continue;
    const int frames = Frames(src);
    if (frames <= 0) continue;
    src.playhead_frames =
        std::fmod(src.playhead_frames + src.scan, (double)frames);
    if (src.playhead_frames < 0) src.playhead_frames += frames;
  }
  lfo_phase_ += lfo_rate_ * (bpm_ / 240.0) / SAMPLE_RATE;
  lfo_phase_ -= std::floor(lfo_phase_);

  ReapFinishedNotes(now);

  // Decide whether a grain fires this sample.
  bool fire = false;
  if (sync_ > 0) {
    // MidiTick() has already advanced midi_tick past the tick it just ran.
    if (tinfo.is_midi_tick) {
      int tick = tinfo.midi_tick - 1;
      int step = std::max(1, (int)std::lround((double)PPBAR / sync_));
      fire = (tick % step) == 0;
    }
  } else {
    const double period = SAMPLE_RATE / std::max(0.1, rate_);
    if (fire_now_ || now >= next_fire_sample_) {
      fire = true;
      // Keep the grid steady, but don't try to catch up after a long gap.
      if (fire_now_ || now - next_fire_sample_ > period)
        next_fire_sample_ = now + period;
      else
        next_fire_sample_ += period;
    }
  }
  fire_now_ = false;
  if (fire) FireGrain(now);

  StereoVal val = engine_.SumGrains();

  double pan_left = 0.707;
  double pan_right = 0.707;
  calculate_pan_values(Clamp(pan, -1.0, 1.0), &pan_left, &pan_right);
  val.left *= volume * out_gain_ * pan_left;
  val.right *= volume * out_gain_ * pan_right;

  return Effector(val);
}

void GrainCloud::Start() {
  active = true;
  out_gain_target_ = 1.0;
}

void GrainCloud::Stop() {
  out_gain_target_ = 0.0;  // GenNext deactivates once faded out
}

// ── params ────────────────────────────────────────────────────────────────

void GrainCloud::SetParam(std::string name, double val) {
  if (name == "active" || name == "on") {
    Start();
  } else if (name == "pos" || name == "idx" || name == "scan" ||
             name == "tune" || name == "gain" || name == "distortion" ||
             name == "distort") {
    // Without buf[N], per-sample params apply to every sample.
    for (int i = 0; i < num_sources_; i++)
      SetSourceParam(sources_[i], name, val);
  } else if (name == "xfade") {
    xfade_ = Clamp(val, 0.0, 1.0);
  } else if (name == "xmode") {
    xmode_ = (int)Clamp(val, 0, 1);
  } else if (name == "rate" || name == "grains_per_sec") {
    rate_ = Clamp(val, 0.1, 1000.0);
  } else if (name == "sync") {
    sync_ = std::max(0, (int)val);
  } else if (name == "grain_ms" || name == "grain_dur_ms") {
    grain_ms_ = Clamp(val, 1.0, 10000.0);
    engine_.SetGrainDurationFrames(grain_ms_ * SAMPLE_RATE / 1000.0);
  } else if (name == "grain_env") {
    engine_.SetEnvShape(val);
  } else if (name == "grain_attack") {
    engine_.SetAttackSkew(val);
  } else if (name == "grain_ramp" || name == "grain_overlap") {
    engine_.SetOverlap(Clamp(val, 0.0, 0.5));
  } else if (name == "spray" || name == "grain_spray_ms") {
    spray_ms_ = std::max(0.0, val);
    engine_.SetSpray(spray_ms_ / 1000.0 * SAMPLE_RATE);
  } else if (name == "pitch") {
    pitch_ = Clamp(val, -4.0, 4.0);
  } else if (name == "root") {
    root_ = (int)Clamp(val, 0, 127);
  } else if (name == "arp") {
    arp_ = (int)Clamp(val, 0, 3);
  } else if (name == "hold") {
    hold_ = val > 0;
    if (!hold_) ReleaseUnheldNotes();
  } else if (name == "clear") {
    AllNotesOff();
  } else if (name == "drone") {
    drone_ = val > 0;
    if (drone_) fire_now_ = true;
  } else if (name == "attack") {
    attack_ms_ = std::max(0.0, val);
  } else if (name == "release") {
    release_ms_ = std::max(0.0, val);
  } else if (name == "lfo_depth") {
    lfo_depth_ = Clamp(val, 0.0, 100.0);
  } else if (name == "lfo_rate") {
    lfo_rate_ = Clamp(val, 0.0, 64.0);
  } else if (name == "lfo_shape") {
    lfo_shape_ = (int)Clamp(val, 0, 2);
  }
}

// ── websocket state ───────────────────────────────────────────────────────

std::string GrainCloud::StateJson(bool include_waveform) {
  using nlohmann::json;
  json params = {
      {"volume", volume},
      {"pan", pan},
      {"rate", rate_},
      {"sync", sync_},
      {"grain_ms", grain_ms_},
      {"grain_env", engine_.envelope_shape()},
      {"grain_attack", engine_.attack_skew()},
      {"grain_ramp", engine_.grain_overlap()},
      {"spray", spray_ms_},
      {"pitch", pitch_},
      {"root", root_},
      {"arp", arp_},
      {"hold", hold_ ? 1 : 0},
      {"drone", drone_ ? 1 : 0},
      {"attack", attack_ms_},
      {"release", release_ms_},
      {"lfo_depth", lfo_depth_},
      {"lfo_rate", lfo_rate_},
      {"lfo_shape", lfo_shape_},
      {"xfade", xfade_},
      {"xmode", xmode_},
  };

  json bufs = json::array();
  for (int i = 0; i < num_sources_; i++) {
    const Source& src = sources_[i];
    const int frames = Frames(src);
    json b = {
        {"file", src.fb ? BaseName(src.fb->filename_) : ""},
        {"pos", src.pos * 100.0},
        {"scan", src.scan},
        {"tune", src.tune},
        {"gain", src.fb ? src.fb->gain_ : 0.0},
        {"distortion", src.fb ? src.fb->distortion_ : 0.0},
        {"playhead", frames > 0 ? src.playhead_frames / frames : 0.0},
        {"seconds", (double)frames / SAMPLE_RATE},
    };
    if (include_waveform && src.fb) b["waveform"] = src.fb->overview_;
    bufs.push_back(std::move(b));
  }

  json notes = json::array();
  for (const auto& n : notes_)
    if (n.used) notes.push_back({n.midi, n.off_sample >= 0 ? 1 : 0});

  // Each live grain: [buf, position 0-1, progress 0-1, gain].
  json grains = json::array();
  for (const auto& g : engine_.grains()) {
    if (!g.active || !g.audio_buffer || g.audio_buffer->empty()) continue;
    int src_idx = -1;
    for (int i = 0; i < num_sources_; i++)
      if (sources_[i].fb && sources_[i].fb->GetAudioBuffer() == g.audio_buffer)
        src_idx = i;
    if (src_idx < 0) continue;
    double size = (double)g.audio_buffer->size();
    double p = std::fmod(g.audiobuffer_cur_pos, size);
    if (p < 0) p += size;
    double progress = g.grain_len_frames > 0
                          ? (double)g.grain_frame_counter / g.grain_len_frames
                          : 0.0;
    grains.push_back({src_idx, p / size, std::min(1.0, progress), g.gain});
  }

  json state = {
      {"params", params},
      {"bufs", bufs},
      {"notes", notes},
      {"grains", grains},
      {"lfo", lfo_depth_ > 0.0 ? LfoValue() * lfo_depth_ / 100.0 : 0.0},
      {"active", active},
      {"max_grains", engine_.max_grains()},
      {"skipped", grains_skipped_},
  };
  return state.dump();
}

// ── display ───────────────────────────────────────────────────────────────

std::string GrainCloud::Status() {
  std::stringstream ss;
  ss << ((!active || volume == 0) ? ANSI_COLOR_RESET : ANSI_COLOR_RED);
  ss << "GrainCloud //";
  for (int i = 0; i < num_sources_; i++)
    ss << " " << (sources_[i].fb ? sources_[i].fb->filename_ : "");
  ss << "\n";
  ss << "vol:" << volume << " pan:" << pan
     << " pos:" << (int)(sources_[0].pos * 100);
  if (num_sources_ > 1) ss << " xfade:" << xfade_;
  ss << " notes:" << NumSoundingNotes();
  if (sync_ > 0)
    ss << " sync:" << sync_;
  else
    ss << " rate:" << rate_;
  ss << " grain_ms:" << grain_ms_ << ANSI_COLOR_RESET;
  return ss.str();
}

std::string GrainCloud::Info() {
  std::stringstream ss;
  ss << "\n"
     << (active ? ANSI_COLOR_RED : ANSI_COLOR_RESET) << "GrainCloud"
     << ANSI_COLOR_RESET << "  vol:" << volume << " pan:" << pan << "\n";
  ss << std::fixed << std::setprecision(1);
  for (int i = 0; i < num_sources_; i++) {
    const Source& src = sources_[i];
    ss << ANSI_COLOR_WHITE << "buf[" << i << "] "
       << (src.fb ? BaseName(src.fb->filename_) : "") << ANSI_COLOR_RESET
       << "  pos:" << src.pos * 100 << " scan:" << src.scan
       << " tune:" << src.tune << std::setprecision(2)
       << " gain:" << (src.fb ? src.fb->gain_ : 0.0)
       << " distortion:" << (src.fb ? src.fb->distortion_ : 0.0)
       << std::setprecision(1);
    if (Frames(src) == 0)
      ss << COOL_COLOR_PINK2 << "  (empty)" << ANSI_COLOR_RESET;
    ss << "\n";
  }
  if (num_sources_ > 1)
    ss << "xfade:" << std::setprecision(2) << xfade_ << std::setprecision(1)
       << " xmode:" << kXmodeNames[xmode_] << "\n";
  if (sync_ > 0)
    ss << "sync:" << sync_ << " (grains/bar)";
  else
    ss << "rate:" << rate_ << " (grains/s)  sync:0";
  ss << "\n";
  ss << "grain_ms:" << grain_ms_ << " grain_env:" << engine_.envelope_shape()
     << " grain_attack:" << std::setprecision(2) << engine_.attack_skew()
     << " grain_ramp:" << engine_.grain_overlap() << std::setprecision(1)
     << " spray:" << spray_ms_ << "\n";
  ss << "pitch:" << std::setprecision(2) << pitch_ << std::setprecision(1)
     << " root:" << root_ << " arp:" << kArpNames[arp_] << " hold:" << hold_
     << " drone:" << drone_ << " attack:" << attack_ms_
     << " release:" << release_ms_ << "\n";
  ss << "lfo_depth:" << lfo_depth_ << " lfo_rate:" << std::setprecision(2)
     << lfo_rate_ << " lfo_shape:" << kLfoShapeNames[lfo_shape_] << "\n";
  ss << std::defaultfloat;
  ss << "notes:";
  for (const auto& n : notes_)
    if (n.used) ss << " " << n.midi << (n.off_sample >= 0 ? "~" : "");
  ss << "  grains:" << engine_.active_grains() << "/" << engine_.max_grains();
  if (grains_skipped_ > 0)
    ss << COOL_COLOR_PINK2 << " (skipped " << grains_skipped_
       << ": pool full, lower rate or grain_ms)" << ANSI_COLOR_RESET;
  ss << "\n";
  return ss.str();
}

}  // namespace SBAudio

// cppcheck-suppress-file syntaxError
//
// jsEQ panel state: the audio thread copies it into a UiState slot without
// allocating; UiStateSender's thread makes the JSON and sends it.
//
// This binary replaces the global operator new so a test can count the
// allocations made on its own thread while it plays the audio thread's part.
#include "ui_state.h"

#include <fx/basicfilterpass.h>
#include <fx/diffuser.h>
#include <fx/granulate.h>
#include <fx/reverb.h>
#include <fx/stereodelay.h>
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <new>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>
#include <vector>

#include "audio_action_queue.h"
#include "defjams.h"
#include "drum_synth.h"
#include "fmsynth.h"
#include "grain_cloud.h"
#include "granular_looper.h"
#include "imagesounder.h"
#include "mixer.h"
#include "subsynth.h"
#include "tsqueue.hpp"
#include "wavsynth.h"
#include "websocket/ui_state_sender.h"

extern std::unique_ptr<Mixer> global_mixr;
extern Tsqueue<int> audio_reply_queue;

// ── allocation counting ─────────────────────────────────────────────────────

namespace {
thread_local bool t_counting = false;
std::atomic<int> g_allocs{0};

void* CountedAlloc(std::size_t n) {
  if (t_counting) g_allocs.fetch_add(1, std::memory_order_relaxed);
  void* p = std::malloc(n ? n : 1);
  if (!p) throw std::bad_alloc();
  return p;
}
void* CountedAlignedAlloc(std::size_t n, std::align_val_t a) {
  if (t_counting) g_allocs.fetch_add(1, std::memory_order_relaxed);
  void* p = nullptr;
  if (posix_memalign(&p, std::max(sizeof(void*), (std::size_t)a), n ? n : 1))
    throw std::bad_alloc();
  return p;
}

// Counts allocations made on this thread while alive.
class AllocCounter {
 public:
  AllocCounter() {
    g_allocs = 0;
    t_counting = true;
  }
  ~AllocCounter() {
    t_counting = false;
  }
  int count() const {
    return g_allocs.load();
  }
};
}  // namespace

void* operator new(std::size_t n) {
  return CountedAlloc(n);
}
void* operator new[](std::size_t n) {
  return CountedAlloc(n);
}
void* operator new(std::size_t n, std::align_val_t a) {
  return CountedAlignedAlloc(n, a);
}
void* operator new[](std::size_t n, std::align_val_t a) {
  return CountedAlignedAlloc(n, a);
}
void operator delete(void* p) noexcept {
  std::free(p);
}
void operator delete[](void* p) noexcept {
  std::free(p);
}
void operator delete(void* p, std::size_t) noexcept {
  std::free(p);
}
void operator delete[](void* p, std::size_t) noexcept {
  std::free(p);
}
void operator delete(void* p, std::align_val_t) noexcept {
  std::free(p);
}
void operator delete[](void* p, std::align_val_t) noexcept {
  std::free(p);
}
void operator delete(void* p, std::size_t, std::align_val_t) noexcept {
  std::free(p);
}
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept {
  std::free(p);
}

namespace {

using nlohmann::json;
using SBAudio::GrainCloud;
using SBAudio::UiState;
using SBAudio::UiStateSender;

std::unique_ptr<SBAudio::FileBuffer> MakeBuffer(double hz, int frames,
                                                bool detect) {
  auto fb = std::make_unique<SBAudio::FileBuffer>();
  fb->num_channels_ = 2;
  fb->filename_ = "wavs/drones/test-" + std::to_string((int)hz) + ".aiff";
  auto* buf = fb->GetAudioBuffer();
  buf->resize(frames * 2);
  for (int i = 0; i < frames; i++)
    (*buf)[i * 2] = (*buf)[i * 2 + 1] =
        0.4 * std::sin(2.0 * M_PI * hz * i / SAMPLE_RATE);
  fb->ComputeOverview();
  if (detect) fb->DetectPitch();
  return fb;
}

// A cloud with two samples, notes held and grains in flight.
std::unique_ptr<GrainCloud> BusyCloud() {
  auto gc = std::make_unique<GrainCloud>(MakeBuffer(110, SAMPLE_RATE, true));
  gc->AddBuffer(MakeBuffer(220, SAMPLE_RATE, false));
  gc->SetParam("rate", 200);
  gc->SetParam("grain_ms", 200);
  gc->SetParam("lfo_depth", 5);
  for (int n : {48, 52, 55}) {
    midi_event ev;
    ev.event_type = MIDI_ON;
    ev.data1 = n;
    ev.data2 = 100;
    gc->NoteOn(ev);
  }
  mixer_timing_info t{};
  t.bpm = 120;
  for (int i = 0; i < SAMPLE_RATE / 4; i++) {
    t.cur_sample = i;
    gc->GenNext(t);
  }
  return gc;
}

TEST(UiStateTest, CounterSeesAllocations) {
  // Guards the tests below against passing because nothing is counted.
  AllocCounter count;
  std::vector<double> v(100);
  std::string s(100, 'x');
  EXPECT_GE(count.count(), 2);
}

TEST(UiStateTest, CloudCaptureDoesNotAllocate) {
  auto gc = BusyCloud();
  auto st = std::make_unique<UiState>();
  int allocs;
  {
    AllocCounter count;
    st->Reset(UiState::Kind::kState);
    gc->CaptureUi(*st, /*include_waveform=*/true);
    allocs = count.count();
  }
  EXPECT_EQ(allocs, 0);
  // And it did capture something real.
  EXPECT_EQ(st->num_bufs, 2);
  EXPECT_EQ(st->num_notes, 3);
  EXPECT_GT(st->num_grains, 10);
  EXPECT_EQ(st->bufs[0].waveform_len, SBAudio::FileBuffer::kOverviewPoints);
  EXPECT_STREQ(st->bufs[0].file, "test-110.aiff");
  EXPECT_TRUE(st->bufs[0].has_detected);
  EXPECT_FALSE(st->bufs[1].has_detected);
}

// Every generator's panel state, effects included, is captured on the audio
// thread too.
template <class Gen>
int AllocsToCapture(Gen& gen) {
  auto st = std::make_unique<UiState>();
  st->Reset(UiState::Kind::kState);
  AllocCounter count;
  gen.CaptureUi(*st, /*include_waveform=*/true);
  gen.CaptureFxUi(*st);
  return count.count();
}

TEST(UiStateTest, EveryGeneratorCaptureDoesNotAllocate) {
  global_mixr = std::make_unique<Mixer>();  // tempo-synced delays read it
  auto with_fx = [](SBAudio::SoundGenerator& g) {
    g.AddFx(std::make_shared<StereoDelay>());
    g.AddFx(std::make_shared<Reverb>());
    g.AddFx(std::make_shared<FilterPass>());
    g.AddFx(std::make_shared<Diffuser>());
    g.AddFx(std::make_shared<Granulate>());
  };
  SBAudio::FMSynth fm;
  with_fx(fm);
  SBAudio::SubSynth sub;
  with_fx(sub);
  SBAudio::DrumSynth drums;
  with_fx(drums);
  SBAudio::GranularLooper looper;
  looper.AddBuffer(MakeBuffer(110, SAMPLE_RATE, false));
  looper.AddBuffer(MakeBuffer(220, SAMPLE_RATE, false));
  with_fx(looper);
  SBAudio::WavSynth wav;
  with_fx(wav);
  SBAudio::ImageSounder img("no/such/image.png");

  EXPECT_EQ(AllocsToCapture(fm), 0);
  EXPECT_EQ(AllocsToCapture(sub), 0);
  EXPECT_EQ(AllocsToCapture(drums), 0);
  EXPECT_EQ(AllocsToCapture(looper), 0);
  EXPECT_EQ(AllocsToCapture(wav), 0);
  EXPECT_EQ(AllocsToCapture(img), 0);
  global_mixr.reset();
}

TEST(UiStateTest, SenderHandoffDoesNotAllocate) {
  UiStateSender sender;
  int allocs;
  {
    AllocCounter count;
    UiState* st = sender.Acquire();
    ASSERT_NE(st, nullptr);
    st->Reset(UiState::Kind::kState);
    st->AddParam("volume", 0.5);
    sender.Publish(st);
    UiState* st2 = sender.Acquire();
    sender.Release(st2);
    allocs = count.count();
  }
  EXPECT_EQ(allocs, 0);
}

TEST(UiStateTest, MixerAnswersQueriesWithoutAllocating) {
  global_mixr = std::make_unique<Mixer>();
  UiStateSender sender;
  global_mixr->SetUiStateSender(&sender);
  global_mixr->AddSoundGenerator(BusyCloud());
  audio_reply_queue.pop();  // AddSoundGenerator replies with the new id

  AudioActionItem list(AudioAction::WS_QUERY);
  list.ws_query = "list";
  AudioActionItem state(AudioAction::WS_QUERY);
  state.ws_query = "state";
  state.soundgen_num = 0;
  state.ws_waveform = true;
  AudioActionItem missing(AudioAction::WS_QUERY);
  missing.ws_query = "state";
  missing.soundgen_num = 42;

  int allocs;
  {
    AllocCounter count;
    global_mixr->HandleWsQuery(list);
    global_mixr->HandleWsQuery(state);
    global_mixr->HandleWsQuery(missing);
    allocs = count.count();
  }
  EXPECT_EQ(allocs, 0);

  // The sender's thread turns them into the messages clients expect.
  std::mutex mu;
  std::vector<std::string> sent;
  std::thread th([&] {
    sender.Run(
        [&](const std::string& s) {
          std::lock_guard<std::mutex> lock(mu);
          sent.push_back(s);
        },
        [] { return std::map<int, std::string>{{0, "c"}}; });
  });
  for (int i = 0; i < 200; i++) {
    {
      std::lock_guard<std::mutex> lock(mu);
      if (sent.size() == 3) break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  sender.Stop();
  th.join();
  ASSERT_EQ(sent.size(), 3u);

  bool saw_list = false, saw_state = false, saw_missing = false;
  for (const auto& s : sent) {
    json m = json::parse(s);
    if (m["type"] == "gens") {
      saw_list = true;
      ASSERT_EQ(m["gens"].size(), 1u);
      EXPECT_EQ(m["gens"][0]["name"], "c");
      EXPECT_EQ(m["gens"][0]["gen_type"], "cloud");
      EXPECT_EQ(m["gens"][0]["id"], 0);
    } else if (m.contains("error")) {
      saw_missing = true;
      EXPECT_EQ(m["id"], 42);
    } else {
      saw_state = true;
      EXPECT_EQ(m["gen_type"], "cloud");
      const json& st = m["state"];
      EXPECT_EQ(st["bufs"].size(), 2u);
      EXPECT_EQ(st["bufs"][0]["waveform"].size(), 800u);
      EXPECT_EQ(st["bufs"][0]["file"], "test-110.aiff");
      EXPECT_EQ(st["bufs"][0]["detected"]["method"], "pitch");
      EXPECT_TRUE(st["bufs"][1]["detected"].is_null());
      EXPECT_EQ(st["notes"].size(), 3u);
      EXPECT_GT(st["grains"].size(), 10u);
      EXPECT_EQ(st["params"]["rate"], 200);
      EXPECT_EQ(st["max_grains"], 128);
      EXPECT_TRUE(st["active"].get<bool>());
    }
  }
  EXPECT_TRUE(saw_list && saw_state && saw_missing);
  global_mixr.reset();
}

TEST(UiStateTest, BusySlotsDropRequestsInsteadOfWaiting) {
  UiStateSender sender;  // nobody running Run(): slots never come back
  std::vector<UiState*> held;
  for (int i = 0; i < UiStateSender::kSlots; i++) {
    UiState* st = sender.Acquire();
    ASSERT_NE(st, nullptr);
    st->Reset(UiState::Kind::kState);
    sender.Publish(st);
  }
  EXPECT_EQ(sender.Acquire(), nullptr);
  EXPECT_EQ(sender.dropped(), 1);
}

TEST(UiStateTest, OtherGeneratorsSendVolumeAndPan) {
  struct Plain : SBAudio::SoundGenerator {
    StereoVal GenNext(mixer_timing_info) override {
      return {0, 0};
    }
    std::string Info() override {
      return "";
    }
    std::string Status() override {
      return "";
    }
    void SetParam(std::string, double) override {}
  } plain;
  plain.volume = 0.7;
  auto st = std::make_unique<UiState>();
  st->Reset(UiState::Kind::kState);
  plain.CaptureUi(*st, true);
  EXPECT_EQ(json::parse(SBAudio::UiStateBodyJson(*st)),
            json::parse(R"({"params":{"volume":0.7,"pan":0.0},"fx":[]})"));
}

TEST(UiStateTest, LongFileNamesAndFullArraysAreCutNotOverrun) {
  auto st = std::make_unique<UiState>();
  st->Reset(UiState::Kind::kState);
  UiState::Buf* b = st->AddBuf();
  UiState::SetBufFile(*b, "dir/" + std::string(500, 'x'));
  EXPECT_EQ(std::string(b->file).size(), (size_t)UiState::kFileLen - 1);
  for (int i = 0; i < 1000; i++) st->AddGrain(0, 0, 0, 0, 1);
  EXPECT_EQ(st->num_grains, UiState::kMaxGrains);
  for (int i = 1; i < UiState::kMaxBufs; i++) EXPECT_NE(st->AddBuf(), nullptr);
  EXPECT_EQ(st->AddBuf(), nullptr);  // only kMaxBufs
  for (int i = 0; i < UiState::kMaxFx; i++)
    ASSERT_NE(st->AddFx(i, "delay", true), nullptr);
  EXPECT_EQ(st->AddFx(99, "delay", true), nullptr);
  for (int i = 0; i < 100; i++) st->fx[0].AddParam("x", i);
  EXPECT_EQ(st->fx[0].num_params, UiState::kMaxFxParams);
}

}  // namespace

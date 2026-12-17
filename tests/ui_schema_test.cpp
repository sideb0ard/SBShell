// cppcheck-suppress-file syntaxError
// The UI tables (ui_schema.h): every row must name a param SetParam really
// accepts, and its getter must read back what was set. Plus the schema JSON
// and the websocket messages that use it.
#include "ui_schema.h"

#include <fx/basicfilterpass.h>
#include <fx/diffuser.h>
#include <fx/distortion.h>
#include <fx/djeq.h>
#include <fx/dynamics_processor.h>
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
#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "audio_action_queue.h"
#include "drum_synth.h"
#include "drumsampler.h"
#include "fmsynth.h"
#include "granular_looper.h"
#include "imagesounder.h"
#include "mixer.h"
#include "subsynth.h"
#include "ui_state.h"
#include "wavsynth.h"
#include "websocket/ws_control.h"

extern std::unique_ptr<Mixer> global_mixr;

namespace {

using nlohmann::json;

// Tempo-synced delays (StereoDelay, the drumsynth's per-voice delays) read
// the tempo from the mixer.
class MixerEnv : public ::testing::Environment {
 public:
  void SetUp() override {
    global_mixr = std::make_unique<Mixer>();
  }
  void TearDown() override {
    global_mixr.reset();
  }
};
const auto* const kMixerEnv = ::testing::AddGlobalTestEnvironment(new MixerEnv);
using SBAudio::UiKind;
using SBAudio::UiSpec;

// A value inside the row's range that isn't its default or an end.
double Probe(const UiSpec& s) {
  switch (s.kind) {
    case UiKind::kToggle:
      return 1;
    case UiKind::kChoice:
      return s.max;  // the last choice
    case UiKind::kInt:
      return std::round(s.min + 0.37 * (s.max - s.min));
    case UiKind::kLog:
      return std::sqrt(s.min * s.max) * 1.13;
    default:
      return s.min + 0.37 * (s.max - s.min);
  }
}

// Sets each row through SetParam and reads it back through the getter.
template <class T>
void ExpectRoundTrip(T& obj, const std::set<std::string>& skip = {}) {
  for (const auto& d : T::UiParams()) {
    if (!d.get || skip.count(d.spec.name)) continue;
    const double v = Probe(d.spec);
    obj.SetParam(d.spec.name, v);
    const double got = d.get(obj);
    // 2%: some setters store whole numbers or frames, not exactly v.
    EXPECT_NEAR(got, v, 1e-9 + 0.02 * std::abs(v))
        << d.spec.name << " (group " << d.spec.group << ")";
  }
}

template <class T>
void ExpectWellFormed(const char* what) {
  std::set<std::string> names;
  for (const auto& d : T::UiParams()) {
    const UiSpec& s = d.spec;
    SCOPED_TRACE(std::string(what) + ":" + s.name);
    EXPECT_TRUE(names.insert(s.name).second) << "duplicate";
    EXPECT_LT(s.min, s.max);
    EXPECT_EQ(d.get == nullptr, s.kind == UiKind::kTrigger);
    if (s.kind == UiKind::kLog) EXPECT_GT(s.min, 0);
    if (s.kind == UiKind::kChoice) {
      ASSERT_NE(s.choices, nullptr);
      int n = 1;
      for (const char* c = s.choices; *c; c++) n += *c == '|';
      EXPECT_EQ(n, (int)(s.max - s.min) + 1) << s.choices;
    }
  }
}

std::unique_ptr<SBAudio::FileBuffer> SilentBuffer() {
  auto fb = std::make_unique<SBAudio::FileBuffer>();
  fb->num_channels_ = 2;
  fb->GetAudioBuffer()->assign(SAMPLE_RATE * 2, 0.0);
  fb->ComputeOverview();
  return fb;
}

}  // namespace

// ── Generators ──

TEST(UiSchemaTest, FmSynthRoundTrips) {
  SBAudio::FMSynth fm;
  ExpectWellFormed<SBAudio::FMSynth>("fmsynth");
  ExpectRoundTrip(fm);
}

TEST(UiSchemaTest, SubSynthRoundTrips) {
  SBAudio::SubSynth sub;
  ExpectWellFormed<SBAudio::SubSynth>("subsynth");
  ExpectRoundTrip(sub);
}

TEST(UiSchemaTest, DrumSynthRoundTrips) {
  SBAudio::DrumSynth drums;
  ExpectWellFormed<SBAudio::DrumSynth>("drumsynth");
  ExpectRoundTrip(drums);
}

TEST(UiSchemaTest, LooperRoundTrips) {
  SBAudio::GranularLooper looper;
  looper.AddBuffer(SilentBuffer());
  looper.AddBuffer(SilentBuffer());  // so "primary" has a buffer 1 to pick
  ExpectWellFormed<SBAudio::GranularLooper>("looper");
  ExpectRoundTrip(looper);
}

TEST(UiSchemaTest, SamplerRoundTrips) {
  SBAudio::DrumSampler sampler("no/such/file.wav");
  ExpectWellFormed<SBAudio::DrumSampler>("sample");
  ExpectRoundTrip(sampler, {"pitch"});  // pitch needs a loaded file
}

TEST(UiSchemaTest, WavSynthRoundTrips) {
  SBAudio::WavSynth wav;
  ExpectWellFormed<SBAudio::WavSynth>("wavsynth");
  ExpectRoundTrip(wav);
}

TEST(UiSchemaTest, ImageSounderRoundTrips) {
  SBAudio::ImageSounder img("no/such/image.png");  // params work unloaded
  ExpectWellFormed<SBAudio::ImageSounder>("imagesounder");
  ExpectRoundTrip(img);
}

// ── Effects ──

#define FX_ROUND_TRIP(Cls, name)        \
  TEST(UiSchemaTest, Cls##RoundTrips) { \
    Cls fx;                             \
    ExpectWellFormed<Cls>(name);        \
    ExpectRoundTrip(fx);                \
    EXPECT_STREQ(fx.UiType(), name);    \
  }
FX_ROUND_TRIP(StereoDelay, "delay")
FX_ROUND_TRIP(Distortion, "distort")
FX_ROUND_TRIP(DjEq, "djeq")
FX_ROUND_TRIP(FilterPass, "filter")
FX_ROUND_TRIP(GenZ, "genz")
FX_ROUND_TRIP(Resonator, "resonator")
FX_ROUND_TRIP(Reverb, "reverb")
FX_ROUND_TRIP(Transverb, "transverb")
FX_ROUND_TRIP(Diffuser, "diffuser")
FX_ROUND_TRIP(DynamicsProcessor, "compressor")
FX_ROUND_TRIP(ModDelay, "moddelay")
FX_ROUND_TRIP(ModFilter, "modfilter")
FX_ROUND_TRIP(WaveShaper, "waveshape")
FX_ROUND_TRIP(Granulate, "granulate")
FX_ROUND_TRIP(WaveformSculptor, "sculptor")
FX_ROUND_TRIP(LoFiCrusher, "lofi")
#undef FX_ROUND_TRIP

// UIs pick the panel by type: each generator must say what it is. (The
// drumsynth used to leave it unset and was listed as a subsynth.)
TEST(UiSchemaTest, EveryGeneratorSetsItsType) {
  EXPECT_EQ(SBAudio::FMSynth().type, FMSYNTH_TYPE);
  EXPECT_EQ(SBAudio::SubSynth().type, SUBSYNTH_TYPE);
  EXPECT_EQ(SBAudio::DrumSynth().type, DRUMSYNTH_TYPE);
  EXPECT_EQ(SBAudio::GranularLooper().type, LOOPER_TYPE);
  EXPECT_EQ(SBAudio::DrumSampler("no/such/file.wav").type, DRUMSAMPLER_TYPE);
  EXPECT_EQ(SBAudio::WavSynth().type, WAVSYNTH_TYPE);
  EXPECT_EQ(SBAudio::ImageSounder("no/such/image.png").type, IMAGESOUNDER_TYPE);
}

// ── Schema JSON ──

TEST(UiSchemaTest, SchemaListsEveryGeneratorAndEffect) {
  json schema = json::parse(SBAudio::UiSchemaJson());
  EXPECT_EQ(schema["type"], "schema");
  for (const char* g : {"fmsynth", "subsynth", "looper", "drumsynth", "sample",
                        "wavsynth", "imagesounder"})
    EXPECT_FALSE(schema["gens"][g]["params"].empty()) << g;
  EXPECT_EQ(schema["fx"].size(), 16u);
  json algo = schema["gens"]["fmsynth"]["params"][0];
  EXPECT_EQ(algo["name"], "algo");
  EXPECT_EQ(algo["kind"], "int");
  json wave;
  for (const auto& p : schema["gens"]["fmsynth"]["params"])
    if (p["name"] == "o1wav") wave = p;
  ASSERT_TRUE(wave.contains("choices"));
  EXPECT_EQ(wave["choices"][0], "sine");
  EXPECT_EQ(wave["choices"].size(), 8u);
}

// ── State capture ──

TEST(UiSchemaTest, StateIncludesEffects) {
  SBAudio::FMSynth fm;
  fm.AddFx(std::make_shared<StereoDelay>());
  auto rev = std::make_shared<Reverb>();
  rev->SetParam("wetmx", 42);
  fm.AddFx(rev);
  fm.effects_[1]->enabled_ = false;

  auto st = std::make_unique<SBAudio::UiState>();
  st->Reset(SBAudio::UiState::Kind::kState);
  fm.CaptureUi(*st, false);
  fm.CaptureFxUi(*st);
  json body = json::parse(SBAudio::UiStateBodyJson(*st));
  EXPECT_EQ(body["params"]["algo"], fm.m_settings.m_voice_mode);
  ASSERT_EQ(body["fx"].size(), 2u);
  EXPECT_EQ(body["fx"][0]["slot"], 0);
  EXPECT_EQ(body["fx"][0]["type"], "delay");
  EXPECT_TRUE(body["fx"][0]["params"].contains("ms"));
  EXPECT_EQ(body["fx"][1]["type"], "reverb");
  EXPECT_EQ(body["fx"][1]["enabled"], false);
  EXPECT_DOUBLE_EQ(body["fx"][1]["params"]["wetmx"], 42);
}

TEST(UiSchemaTest, StateSkipsEffectsWhileTheyChange) {
  SBAudio::FMSynth fm;
  fm.AddFx(std::make_shared<StereoDelay>());
  auto st = std::make_unique<SBAudio::UiState>();
  st->Reset(SBAudio::UiState::Kind::kState);
  {
    std::unique_lock<std::shared_mutex> writer(fm.effects_mutex_);
    fm.CaptureFxUi(*st);  // must not wait for the writer
  }
  EXPECT_EQ(st->num_fx, 0);
}

// ── Websocket messages ──

TEST(UiSchemaTest, SchemaMessageIsAnsweredWithoutTheAudioThread) {
  auto parsed = ws_control::ParseClientMessage(R"({"type":"schema"})");
  EXPECT_TRUE(parsed.error.empty());
  EXPECT_TRUE(parsed.wants_schema);
  EXPECT_EQ(parsed.action, nullptr);
}

TEST(UiSchemaTest, SetCanTargetAnEffect) {
  auto parsed = ws_control::ParseClientMessage(
      R"({"type":"set","id":3,"fx":1,"param":"mx","value":0.25})");
  ASSERT_NE(parsed.action, nullptr);
  EXPECT_EQ(parsed.action->fx_id, 1);
  EXPECT_EQ(parsed.action->param_name, "mx");

  auto plain = ws_control::ParseClientMessage(
      R"({"type":"set","id":3,"param":"algo","value":2})");
  ASSERT_NE(plain.action, nullptr);
  EXPECT_EQ(plain.action->fx_id, -1);
}

TEST(UiSchemaTest, NoteZeroIsAllowedForTheKick) {
  auto parsed =
      ws_control::ParseClientMessage(R"({"type":"note","id":1,"note":0})");
  ASSERT_NE(parsed.action, nullptr) << parsed.error;
  EXPECT_EQ(parsed.action->notes[0], 0);
}

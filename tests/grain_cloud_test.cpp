// cppcheck-suppress-file syntaxError
#include "grain_cloud.h"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <set>
#include <vector>

#include "defjams.h"
#include "ui_state.h"

namespace {

// What a jsEQ client receives as "state" for this generator, via the same
// path the mixer uses: CaptureUi into a UiState, then JSON.
std::string StateBody(SBAudio::SoundGenerator& g, bool waveform) {
  auto st = std::make_unique<SBAudio::UiState>();
  st->Reset(SBAudio::UiState::Kind::kState);
  g.CaptureUi(*st, waveform);
  return SBAudio::UiStateBodyJson(*st);
}

using SBAudio::FileBuffer;
using SBAudio::GrainCloud;

// Two seconds of stereo noise-free tone.
std::unique_ptr<FileBuffer> MakeBuffer(int frames = SAMPLE_RATE * 2) {
  auto fb = std::make_unique<FileBuffer>();
  fb->num_channels_ = 2;
  auto* buf = fb->GetAudioBuffer();
  buf->resize(frames * 2);
  for (int i = 0; i < frames; i++) {
    double v = std::sin(2.0 * M_PI * 220.0 * i / SAMPLE_RATE);
    (*buf)[i * 2] = v;
    (*buf)[i * 2 + 1] = v;
  }
  return fb;
}

// Mimics the mixer's per-sample loop: cur_sample advances, and on a MIDI tick
// MidiTick() runs and midi_tick is incremented before GenNext sees it.
class Clock {
 public:
  explicit Clock(float bpm = 120.0f) {
    tinfo_.bpm = bpm;
    tinfo_.cur_sample = -1;
    frames_per_tick_ = (60.0 / bpm * SAMPLE_RATE) / PPQN;
  }
  mixer_timing_info Next() {
    tinfo_.cur_sample++;
    tinfo_.is_midi_tick = false;
    if (tinfo_.cur_sample >= next_tick_) {
      next_tick_ += frames_per_tick_;
      tinfo_.is_midi_tick = true;
      tinfo_.midi_tick++;
    }
    return tinfo_;
  }

 private:
  mixer_timing_info tinfo_{};
  double frames_per_tick_;
  double next_tick_{0};
};

midi_event Note(int midi, int vel = 127) {
  midi_event ev;
  ev.event_type = MIDI_ON;
  ev.data1 = midi;
  ev.data2 = vel;
  return ev;
}

double RunAndMeasure(GrainCloud& gc, Clock& clk, int samples) {
  double energy = 0;
  for (int i = 0; i < samples; i++) {
    StereoVal v = gc.GenNext(clk.Next());
    energy += v.left * v.left + v.right * v.right;
  }
  return energy;
}

TEST(GrainCloudTest, SilentWithoutNotesUnlessDrone) {
  GrainCloud gc(MakeBuffer());
  Clock clk;
  EXPECT_EQ(RunAndMeasure(gc, clk, SAMPLE_RATE / 2), 0.0);
  EXPECT_EQ(gc.grains_launched(), 0);

  gc.SetParam("drone", 1);
  EXPECT_GT(RunAndMeasure(gc, clk, SAMPLE_RATE / 2), 1.0);
  EXPECT_GT(gc.grains_launched(), 0);
  EXPECT_DOUBLE_EQ(gc.last_pitch_ratio(), 1.0);
}

TEST(GrainCloudTest, FreeRateFiresGrainsPerSecond) {
  GrainCloud gc(MakeBuffer());
  Clock clk;
  gc.SetParam("rate", 20);
  gc.SetParam("grain_ms", 50);
  gc.NoteOn(Note(60));
  RunAndMeasure(gc, clk, SAMPLE_RATE);
  EXPECT_NEAR(gc.grains_launched(), 20, 1);
}

TEST(GrainCloudTest, SyncFiresOnTempoGrid) {
  GrainCloud gc(MakeBuffer());
  Clock clk(120.0f);  // one bar = 2 s
  gc.SetParam("sync", 16);
  gc.SetParam("rate", 500);  // ignored in sync mode
  gc.SetParam("grain_ms", 30);
  gc.NoteOn(Note(60));
  RunAndMeasure(gc, clk, SAMPLE_RATE * 2);
  EXPECT_EQ(gc.grains_launched(), 16);

  gc.SetParam("sync", 3);  // triplet halves
  int64_t before = gc.grains_launched();
  RunAndMeasure(gc, clk, SAMPLE_RATE * 2);
  EXPECT_EQ(gc.grains_launched() - before, 3);
}

// Collect the pitch of each successive grain.
std::vector<double> GrainPitches(GrainCloud& gc, int count) {
  Clock clk;
  std::vector<double> pitches;
  int64_t seen = gc.grains_launched();
  for (int i = 0; i < SAMPLE_RATE * 10 && (int)pitches.size() < count; i++) {
    gc.GenNext(clk.Next());
    if (gc.grains_launched() != seen) {
      seen = gc.grains_launched();
      pitches.push_back(gc.last_pitch_ratio());
    }
  }
  return pitches;
}

double Semi(int n) {
  return std::pow(2.0, n / 12.0);
}

TEST(GrainCloudTest, GrainsCycleThroughNotesInPlayedOrder) {
  GrainCloud gc(MakeBuffer());
  gc.SetParam("rate", 50);
  gc.SetParam("grain_ms", 10);
  gc.SetParam("attack", 0);
  gc.NoteOn(Note(60));
  gc.NoteOn(Note(67));
  gc.NoteOn(Note(64));
  auto p = GrainPitches(gc, 6);
  ASSERT_EQ(p.size(), 6u);
  const double want[] = {1.0, Semi(7), Semi(4)};
  for (int i = 0; i < 6; i++) EXPECT_NEAR(p[i], want[i % 3], 1e-9) << i;
}

TEST(GrainCloudTest, ArpUpAndDownSortNotes) {
  GrainCloud gc(MakeBuffer());
  gc.SetParam("rate", 50);
  gc.SetParam("grain_ms", 10);
  gc.SetParam("attack", 0);
  gc.NoteOn(Note(67));
  gc.NoteOn(Note(60));
  gc.NoteOn(Note(64));
  gc.SetParam("arp", 1);
  auto up = GrainPitches(gc, 3);
  ASSERT_EQ(up.size(), 3u);
  // The arp counter keeps running, so check the order rather than the phase.
  std::vector<double> sorted_up = {1.0, Semi(4), Semi(7)};
  int start = 0;
  while (start < 3 && std::abs(sorted_up[start] - up[0]) > 1e-9) start++;
  ASSERT_LT(start, 3);
  for (int i = 0; i < 3; i++)
    EXPECT_NEAR(up[i], sorted_up[(start + i) % 3], 1e-9);

  gc.SetParam("arp", 2);
  auto down = GrainPitches(gc, 3);
  ASSERT_EQ(down.size(), 3u);
  EXPECT_TRUE((down[0] > down[1] && down[1] > down[2]) ||
              (down[1] > down[2] && down[2] > down[0]) ||
              (down[2] > down[0] && down[0] > down[1]));
}

TEST(GrainCloudTest, RootAndGlobalPitchSetRatio) {
  GrainCloud gc(MakeBuffer());
  gc.SetParam("rate", 50);
  gc.SetParam("attack", 0);
  gc.SetParam("root", 48);
  gc.NoteOn(Note(60));
  auto p = GrainPitches(gc, 1);
  ASSERT_EQ(p.size(), 1u);
  EXPECT_NEAR(p[0], 2.0, 1e-9);

  gc.SetParam("pitch", -0.5);  // reverse at half speed
  p = GrainPitches(gc, 1);
  ASSERT_EQ(p.size(), 1u);
  EXPECT_NEAR(p[0], -1.0, 1e-9);
}

TEST(GrainCloudTest, NoteOffReleasesThenGoesSilent) {
  GrainCloud gc(MakeBuffer());
  Clock clk;
  gc.SetParam("rate", 40);
  gc.SetParam("grain_ms", 20);
  gc.SetParam("release", 100);
  gc.NoteOn(Note(60));
  RunAndMeasure(gc, clk, SAMPLE_RATE / 4);
  midi_event off = Note(60);
  off.event_type = MIDI_OFF;
  gc.NoteOff(off);
  EXPECT_EQ(gc.NumSoundingNotes(), 1);      // releasing
  RunAndMeasure(gc, clk, SAMPLE_RATE / 5);  // past the 100 ms release
  EXPECT_EQ(gc.NumSoundingNotes(), 0);
  int64_t launched = gc.grains_launched();
  EXPECT_EQ(RunAndMeasure(gc, clk, SAMPLE_RATE / 4), 0.0);
  EXPECT_EQ(gc.grains_launched(), launched);
}

TEST(GrainCloudTest, HoldLatchesNotesUntilReleased) {
  GrainCloud gc(MakeBuffer());
  Clock clk;
  gc.SetParam("release", 0);
  gc.SetParam("hold", 1);
  gc.NoteOn(Note(60));
  midi_event off = Note(60);
  off.event_type = MIDI_OFF;
  gc.NoteOff(off);
  RunAndMeasure(gc, clk, 1000);
  EXPECT_EQ(gc.NumSoundingNotes(), 1);
  gc.SetParam("hold", 0);
  RunAndMeasure(gc, clk, 10);
  EXPECT_EQ(gc.NumSoundingNotes(), 0);
}

TEST(GrainCloudTest, PosAndLfoSetGrainStart) {
  const int frames = SAMPLE_RATE * 2;
  GrainCloud gc(MakeBuffer(frames));
  Clock clk;
  gc.SetParam("drone", 1);
  gc.SetParam("rate", 100);
  gc.SetParam("grain_ms", 5);
  gc.SetParam("pos", 50);
  RunAndMeasure(gc, clk, 100);
  EXPECT_EQ(gc.last_read_idx(), frames);  // frame frames/2, stereo

  gc.SetParam("lfo_depth", 10);
  gc.SetParam("lfo_rate", 4);
  std::set<int> starts;
  int lo = frames * 2, hi = 0;
  int64_t seen = gc.grains_launched();
  for (int i = 0; i < SAMPLE_RATE * 2; i++) {
    gc.GenNext(clk.Next());
    if (gc.grains_launched() != seen) {
      seen = gc.grains_launched();
      lo = std::min(lo, gc.last_read_idx());
      hi = std::max(hi, gc.last_read_idx());
      starts.insert(gc.last_read_idx());
    }
  }
  // +/-10% of the sample around the middle, in interleaved samples.
  EXPECT_GE(lo, (int)(frames * 0.8) - 4);
  EXPECT_LE(hi, (int)(frames * 1.2) + 4);
  EXPECT_LT(lo, (int)(frames * 0.85));
  EXPECT_GT(hi, (int)(frames * 1.15));
  EXPECT_GE(starts.size(),
            40u);  // 0.5 s LFO period x 100 grains/s = 50 distinct
  for (int s : starts) EXPECT_EQ(s % 2, 0) << "stereo frame alignment";
}

TEST(GrainCloudTest, ScanMovesPlayhead) {
  const int frames = SAMPLE_RATE * 2;
  GrainCloud gc(MakeBuffer(frames));
  Clock clk;
  gc.SetParam("drone", 1);
  gc.SetParam("rate", 100);
  gc.SetParam("scan", 1);
  RunAndMeasure(gc, clk, SAMPLE_RATE / 2);
  // Half a second of real-time scan: ~frame 22050, interleaved ~44100.
  EXPECT_NEAR(gc.last_read_idx(), SAMPLE_RATE, SAMPLE_RATE / 50);
}

TEST(GrainCloudTest, PoolFullIsCountedNotCrashed) {
  GrainCloud gc(MakeBuffer());
  Clock clk;
  gc.SetParam("drone", 1);
  gc.SetParam("rate", 400);
  gc.SetParam("grain_ms", 1000);  // 400 overlapping grains > 64 slots
  RunAndMeasure(gc, clk, SAMPLE_RATE / 2);
  EXPECT_EQ(gc.engine().active_grains(), GrainCloud::kMaxGrains);
  EXPECT_GT(gc.grains_skipped(), 0);
}

TEST(GrainCloudTest, StopFadesOutAndDeactivates) {
  GrainCloud gc(MakeBuffer());
  Clock clk;
  gc.SetParam("drone", 1);
  RunAndMeasure(gc, clk, SAMPLE_RATE / 4);
  gc.Stop();
  RunAndMeasure(gc, clk, SAMPLE_RATE / 50);  // 20 ms > 10 ms fade
  EXPECT_FALSE(gc.active);
  EXPECT_EQ(RunAndMeasure(gc, clk, 1000), 0.0);
  gc.Start();
  EXPECT_GT(RunAndMeasure(gc, clk, SAMPLE_RATE / 4), 0.0);
}

TEST(GrainCloudTest, VolumeIsApplied) {
  GrainCloud a(MakeBuffer());
  GrainCloud b(MakeBuffer());
  for (auto* gc : {&a, &b}) gc->SetParam("drone", 1);
  b.SetVolume(0.5);
  Clock ca, cb;
  double ea = RunAndMeasure(a, ca, SAMPLE_RATE / 4);
  double eb = RunAndMeasure(b, cb, SAMPLE_RATE / 4);
  EXPECT_NEAR(eb / ea, 0.25, 0.01);
}

// ── two samples ─────────────────────────────────────────────────────────

// Count grains per source over `samples` samples.
std::array<int, 2> SourceCounts(GrainCloud& gc, Clock& clk, int samples) {
  std::array<int, 2> counts{0, 0};
  int64_t seen = gc.grains_launched();
  for (int i = 0; i < samples; i++) {
    gc.GenNext(clk.Next());
    int64_t now = gc.grains_launched();
    if (now != seen) {
      // In mix mode one firing can launch from both; the last one is
      // reported, so count the difference by source pairs.
      if (now - seen == 2) {
        counts[0]++;
        counts[1]++;
      } else {
        counts[gc.last_source()]++;
      }
      seen = now;
    }
  }
  return counts;
}

TEST(GrainCloudTest, AddBufferAcceptsOneMoreSample) {
  GrainCloud gc(MakeBuffer());
  EXPECT_EQ(gc.num_sources(), 1);
  gc.AddBuffer(MakeBuffer(SAMPLE_RATE));
  EXPECT_EQ(gc.num_sources(), 2);
  gc.AddBuffer(MakeBuffer(SAMPLE_RATE));  // full: ignored
  EXPECT_EQ(gc.num_sources(), 2);
}

TEST(GrainCloudTest, MixXfadePicksWhichSamplesFire) {
  GrainCloud gc(MakeBuffer());
  gc.AddBuffer(MakeBuffer(SAMPLE_RATE));
  Clock clk;
  gc.SetParam("drone", 1);
  gc.SetParam("rate", 20);
  gc.SetParam("grain_ms", 20);

  // Default xfade 0.5: every firing launches from both samples.
  auto both = SourceCounts(gc, clk, SAMPLE_RATE);
  EXPECT_NEAR(both[0], 20, 1);
  EXPECT_EQ(both[0], both[1]);

  gc.SetParam("xfade", 0);
  auto only0 = SourceCounts(gc, clk, SAMPLE_RATE);
  EXPECT_NEAR(only0[0], 20, 1);
  EXPECT_EQ(only0[1], 0);

  gc.SetParam("xfade", 1);
  auto only1 = SourceCounts(gc, clk, SAMPLE_RATE);
  EXPECT_EQ(only1[0], 0);
  EXPECT_NEAR(only1[1], 20, 1);
}

TEST(GrainCloudTest, ScatterPicksOneSamplePerGrain) {
  GrainCloud gc(MakeBuffer());
  gc.AddBuffer(MakeBuffer(SAMPLE_RATE));
  Clock clk;
  gc.SetParam("drone", 1);
  gc.SetParam("rate", 200);
  gc.SetParam("grain_ms", 5);
  gc.SetParam("xmode", 1);
  gc.SetParam("xfade", 0.25);
  srand(1234);
  auto c = SourceCounts(gc, clk, SAMPLE_RATE * 2);  // ~400 grains
  int total = c[0] + c[1];
  EXPECT_NEAR(total, 400, 2);
  EXPECT_NEAR((double)c[1] / total, 0.25, 0.06);
}

TEST(GrainCloudTest, PerSamplePosAndTune) {
  const int frames0 = SAMPLE_RATE * 2, frames1 = SAMPLE_RATE;
  GrainCloud gc(MakeBuffer(frames0));
  gc.AddBuffer(MakeBuffer(frames1));
  Clock clk;
  gc.SetParam("drone", 1);
  gc.SetParam("rate", 100);
  gc.SetParam("xfade", 1);  // only sample 1
  gc.SetParam("pos", 50);   // global: both samples
  RunAndMeasure(gc, clk, 1000);
  EXPECT_EQ(gc.last_source(), 1);
  EXPECT_EQ(gc.last_read_idx(), frames1);  // middle frame, stereo

  gc.SetSubParam(1, "pos", 25);
  gc.SetSubParam(1, "tune", 7);
  RunAndMeasure(gc, clk, 1000);
  EXPECT_EQ(gc.last_read_idx(), frames1 / 2);
  EXPECT_NEAR(gc.last_pitch_ratio(), Semi(7), 1e-9);

  gc.SetParam("xfade", 0);  // sample 0 kept pos 50 and no tune
  RunAndMeasure(gc, clk, 1000);
  EXPECT_EQ(gc.last_source(), 0);
  EXPECT_EQ(gc.last_read_idx(), frames0);
  EXPECT_NEAR(gc.last_pitch_ratio(), 1.0, 1e-9);

  gc.SetSubParam(5, "pos", 10);  // no such sample: ignored, no crash
}

TEST(GrainCloudTest, SecondSampleStartsAtFirstSamplesPos) {
  const int frames1 = SAMPLE_RATE;
  GrainCloud gc(MakeBuffer());
  gc.SetParam("pos", 40);
  gc.AddBuffer(MakeBuffer(frames1));
  Clock clk;
  gc.SetParam("drone", 1);
  gc.SetParam("xfade", 1);
  RunAndMeasure(gc, clk, 100);
  EXPECT_EQ(gc.last_read_idx(), (int)(frames1 * 0.4) * 2);
}

TEST(GrainCloudTest, MissingSecondSampleDoesNotStopFirst) {
  GrainCloud gc(MakeBuffer());
  gc.AddBuffer(std::make_unique<FileBuffer>());  // empty, like a bad path
  Clock clk;
  gc.SetParam("drone", 1);
  EXPECT_GT(RunAndMeasure(gc, clk, SAMPLE_RATE / 4), 1.0);
}

// A stereo tone at a MIDI pitch (a few harmonics), with its pitch detected the
// way cloud() and add_buf do it.
std::unique_ptr<FileBuffer> MakeDetected(double midi,
                                         int frames = SAMPLE_RATE) {
  auto fb = std::make_unique<FileBuffer>();
  fb->num_channels_ = 2;
  auto* buf = fb->GetAudioBuffer();
  buf->resize(frames * 2);
  const double hz = 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
  for (int i = 0; i < frames; i++) {
    double v = 0.0;
    for (int k = 1; k <= 4; k++)
      v += std::sin(2.0 * M_PI * hz * k * i / SAMPLE_RATE) / k;
    (*buf)[i * 2] = (*buf)[i * 2 + 1] = 0.3 * v;
  }
  fb->DetectPitch();
  return fb;
}

// Pitch ratio of the next grain from sample `idx` (via xfade in mix mode).
double NextRatioFrom(GrainCloud& gc, int idx) {
  gc.SetParam("xfade", idx == 0 ? 0.0 : 1.0);
  auto p = GrainPitches(gc, 1);
  return p.empty() ? 0.0 : p[0];
}

TEST(GrainCloudTest, DetectedRootMakesNotesPlayInTune) {
  GrainCloud gc(MakeDetected(45));  // A2
  gc.SetParam("rate", 50);
  gc.SetParam("attack", 0);
  gc.NoteOn(Note(45));  // A2: the sample as it is
  auto p = GrainPitches(gc, 1);
  ASSERT_EQ(p.size(), 1u);
  EXPECT_NEAR(p[0], 1.0, 0.005);

  gc.NoteOff(Note(45));
  gc.SetParam("release", 0);
  gc.NoteOn(Note(57));  // an octave up
  p = GrainPitches(gc, 1);
  ASSERT_EQ(p.size(), 1u);
  EXPECT_NEAR(p[0], 2.0, 0.01);
}

TEST(GrainCloudTest, DetectedRootCorrectsCents) {
  GrainCloud gc(MakeDetected(52.3));  // E3, 30 cents sharp
  gc.SetParam("rate", 50);
  gc.SetParam("attack", 0);
  gc.NoteOn(Note(52));
  auto p = GrainPitches(gc, 1);
  ASSERT_EQ(p.size(), 1u);
  // Played back 30 cents lower: in tune with E3.
  EXPECT_NEAR(p[0], std::pow(2.0, -0.3 / 12.0), 0.003);
}

TEST(GrainCloudTest, TwoSamplesInDifferentKeysBothFollowTheNote) {
  GrainCloud gc(MakeDetected(45));  // A2
  gc.AddBuffer(MakeDetected(50));   // D3
  gc.SetParam("rate", 50);
  gc.SetParam("attack", 0);
  gc.NoteOn(Note(50));                               // D3
  EXPECT_NEAR(NextRatioFrom(gc, 0), Semi(5), 0.01);  // A2 up to D3
  EXPECT_NEAR(NextRatioFrom(gc, 1), 1.0, 0.005);     // already D3
}

TEST(GrainCloudTest, RootParamSetsOneOrAllAndMinusOneRestoresDetected) {
  GrainCloud gc(MakeDetected(45));
  gc.AddBuffer(MakeDetected(50));
  gc.SetParam("rate", 50);
  gc.SetParam("attack", 0);
  gc.NoteOn(Note(60));

  gc.SetSubParam(1, "root", 48);  // just sample 1
  EXPECT_NEAR(NextRatioFrom(gc, 1), Semi(12), 1e-9);
  EXPECT_NEAR(NextRatioFrom(gc, 0), Semi(15), 0.01);  // still detected A2

  gc.SetParam("root", 60);  // every sample
  EXPECT_NEAR(NextRatioFrom(gc, 0), 1.0, 1e-9);
  EXPECT_NEAR(NextRatioFrom(gc, 1), 1.0, 1e-9);

  gc.SetParam("root", -1);  // back to what was detected
  EXPECT_NEAR(NextRatioFrom(gc, 0), Semi(15), 0.01);
  EXPECT_NEAR(NextRatioFrom(gc, 1), Semi(10), 0.01);
}

TEST(GrainCloudTest, NoDetectionMeansC4Root) {
  // MakeBuffer() doesn't run detection: root stays at 60, as before.
  GrainCloud gc(MakeBuffer());
  gc.AddBuffer(MakeDetected(45));
  gc.SetParam("rate", 50);
  gc.SetParam("attack", 0);
  gc.NoteOn(Note(60));
  EXPECT_NEAR(NextRatioFrom(gc, 0), 1.0, 1e-9);
  EXPECT_NEAR(NextRatioFrom(gc, 1), Semi(15), 0.01);
  gc.SetSubParam(0, "root", -1);  // nothing detected: back to C4
  EXPECT_NEAR(NextRatioFrom(gc, 0), 1.0, 1e-9);
}

TEST(GrainCloudTest, DroneIgnoresRoot) {
  GrainCloud gc(MakeDetected(45));
  gc.SetParam("drone", 1);
  gc.SetParam("rate", 50);
  auto p = GrainPitches(gc, 1);
  ASSERT_EQ(p.size(), 1u);
  EXPECT_NEAR(p[0], 1.0, 1e-9);  // the sample's own pitch
}

TEST(GrainCloudTest, StateJsonReportsRootAndDetection) {
  GrainCloud gc(MakeDetected(45));
  gc.AddBuffer(MakeBuffer());
  std::string js = StateBody(gc, false);
  EXPECT_NE(js.find("\"detected\":{\"confidence\""), std::string::npos) << js;
  EXPECT_NE(js.find("\"method\":\"pitch\""), std::string::npos);
  EXPECT_NE(js.find("\"detected\":null"), std::string::npos);  // buf 1
  EXPECT_EQ(js.find("\"params\":{\"root\""), std::string::npos);
  EXPECT_NE(gc.Info().find("root:A2"), std::string::npos) << gc.Info();
}

}  // namespace

// cppcheck-suppress-file syntaxError
#include "xfader.h"

#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <string>

#include "audio_action_queue.h"
#include "grain_cloud.h"
#include "mixer.h"
#include "tsqueue.hpp"

extern std::unique_ptr<Mixer> global_mixr;
extern Tsqueue<int> audio_reply_queue;

TEST(XFaderTest, StatusNamesEachSide) {
  XFader xf;
  xf.Assign(LEFT, 0);
  xf.Assign(RIGHT, 1);
  xf.Assign(RIGHT, 2);
  std::string s = xf.Status({{0, "dx"}, {1, "lp"}, {2, "sbdrum"}});
  EXPECT_NE(s.find("[ dx ]"), std::string::npos) << s;
  EXPECT_NE(s.find("[ lp sbdrum ]"), std::string::npos) << s;
}

TEST(XFaderTest, StatusShowsIdForUnnamedGenerator) {
  // e.g. xassign(0, fmsynth()), or names that lag a fresh assignment. This
  // runs on the audio thread (ps), so it must not throw.
  XFader xf;
  xf.Assign(LEFT, 0);
  xf.Assign(RIGHT, 7);
  std::string s;
  EXPECT_NO_THROW(s = xf.Status({{0, "dx"}}));
  EXPECT_NE(s.find("[ s7 ]"), std::string::npos) << s;
}

TEST(XFaderTest, GeneratorStaysOnOneSide) {
  XFader xf;
  xf.Assign(LEFT, 3);
  xf.Assign(RIGHT, 3);  // refused: already on the left
  std::string s = xf.Status({{3, "dx"}});
  EXPECT_NE(s.find("[ dx ] <"), std::string::npos) << s;
  EXPECT_NE(s.find("> [ ]"), std::string::npos) << s;
  xf.Clear();
  s = xf.Status({{3, "dx"}});
  EXPECT_NE(s.find("[ ] <"), std::string::npos) << s;
}

TEST(XFaderTest, UnassignedGeneratorsAreUntouched) {
  XFader xf;
  xf.Assign(LEFT, 0);
  EXPECT_DOUBLE_EQ(xf.GetValueFor(5), 1.0);
  EXPECT_NEAR(xf.GetValueFor(0), std::cos(M_PI / 4), 1e-12);  // centre
}

TEST(XFaderTest, RemoveTakesGeneratorOffItsSide) {
  XFader xf;
  xf.Assign(LEFT, 0);
  xf.Assign(LEFT, 1);
  xf.Remove(LEFT, 1);
  EXPECT_DOUBLE_EQ(xf.GetValueFor(1), 1.0);  // unassigned again
  EXPECT_NEAR(xf.GetValueFor(0), std::cos(M_PI / 4), 1e-12);
  std::string s = xf.Status({{0, "dx"}, {1, "lp"}});
  EXPECT_NE(s.find("[ dx ] <"), std::string::npos) << s;

  xf.Remove(RIGHT, 0);  // not on the right: no change
  EXPECT_NEAR(xf.GetValueFor(0), std::cos(M_PI / 4), 1e-12);
  xf.Remove(7, 0);  // not a side: ignored
  EXPECT_NEAR(xf.GetValueFor(0), std::cos(M_PI / 4), 1e-12);

  // Once removed, it can go on the other side.
  xf.Assign(RIGHT, 1);
  s = xf.Status({{0, "dx"}, {1, "lp"}});
  EXPECT_NE(s.find("> [ lp ]"), std::string::npos) << s;
}

// xremove() queues MIXER_XFADE_REMOVE: the mixer used to ignore it.
TEST(XFaderTest, MixerHandlesRemoveAction) {
  global_mixr = std::make_unique<Mixer>();
  for (int i = 0; i < 2; i++) {
    global_mixr->AddSoundGenerator(std::make_unique<SBAudio::GrainCloud>(
        std::make_unique<SBAudio::FileBuffer>()));
    audio_reply_queue.pop();
  }
  auto act = [](AudioAction type, unsigned side, std::vector<int> gens) {
    auto a = std::make_unique<AudioActionItem>(type);
    a->xfade_channel = side;
    a->group_of_soundgens = gens;
    global_mixr->ProcessActionMessage(std::move(a));
  };
  act(AudioAction::MIXER_XFADE_ASSIGN, LEFT, {0, 1});
  EXPECT_NE(global_mixr->xfader_.GetValueFor(1), 1.0);
  act(AudioAction::MIXER_XFADE_REMOVE, LEFT, {1});
  EXPECT_DOUBLE_EQ(global_mixr->xfader_.GetValueFor(1), 1.0);
  EXPECT_NE(global_mixr->xfader_.GetValueFor(0), 1.0);  // still assigned
  global_mixr.reset();
}

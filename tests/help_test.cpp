#include "help.h"

#include <string>
#include <vector>

#include "gtest/gtest.h"
#include "help_commands.h"
#include "interpreter/builtins.hpp"

namespace {

// Every builtin needs a `help <name>` entry. If this fails after adding a
// builtin, add it to kCommands in src/help_commands.cpp.
TEST(HelpTest, EveryBuiltinHasCommandHelp) {
  std::vector<std::string> missing;
  for (const auto& [name, fn] : builtin::built_ins) {
    if (!FindCommandHelp(name)) missing.push_back(name);
  }
  EXPECT_TRUE(missing.empty()) << "Builtins without help: " << [&] {
    std::string s;
    for (const auto& m : missing) s += m + " ";
    return s;
  }();
}

// Entries for things that aren't builtins would be stale docs.
TEST(HelpTest, EveryHelpEntryIsABuiltin) {
  for (const auto& c : CommandHelpTable()) {
    EXPECT_TRUE(builtin::built_ins.count(c.name)) << "No builtin: " << c.name;
  }
}

TEST(HelpTest, HelpSchedShowsArgumentOrder) {
  std::string out = build_help("sched");
  EXPECT_NE(out.find("sched(when, start_val, end_val, time"),
            std::string::npos);
}

TEST(HelpTest, HelpXfadeShowsHowToAssignAndClear) {
  std::string out = FormatCommandHelp(*FindCommandHelp("xfade"));
  for (const char* want :
       {"xassign(0, dx)", "xassign(1, [lp, sbdrum])", "xclear()",
        "set mixer:xfader:fade_tics", "set mixer:xfader:xpos"})
    EXPECT_NE(out.find(want), std::string::npos) << want << "\n" << out;
}

TEST(HelpTest, HelpXfaderCoversAssigningAndMoving) {
  for (const char* topic : {"xfader", "crossfader"}) {
    std::string out = build_help(topic);
    for (const char* want :
         {"xassign(0, dx)", "xremove(1, sbdrum)", "xclear()", "xfade(1)",
          "set mixer:xfader:xpos", "set mixer:xfader:fade_tics"})
      EXPECT_NE(out.find(want), std::string::npos)
          << topic << ": " << want << "\n"
          << out;
  }
  EXPECT_NE(build_help("").find("help xfader"), std::string::npos);
}

TEST(HelpTest, CrossfaderCommandsPointToXfaderHelp) {
  for (const char* cmd : {"xfade", "xassign", "xremove", "xclear"})
    EXPECT_NE(FormatCommandHelp(*FindCommandHelp(cmd)).find("help xfader"),
              std::string::npos)
        << cmd;
  // xfade itself shows both halves: assigning and moving.
  std::string out = FormatCommandHelp(*FindCommandHelp("xfade"));
  EXPECT_NE(out.find("xremove(1, sbdrum)"), std::string::npos) << out;
  EXPECT_NE(out.find("Then move the fader"), std::string::npos) << out;
}

TEST(HelpTest, UnknownTopicSuggestsSimilarCommands) {
  std::string out = build_help("note");
  EXPECT_NE(out.find("note_on_at"), std::string::npos);
}

TEST(HelpTest, HelpVizCoversAllDrawFunctions) {
  std::string out = build_help("viz");
  for (const char* fn : {"draw_bar(", "draw_plot(", "draw_array(",
                         "draw_graph(", "freqview(", "log("}) {
    EXPECT_NE(out.find(fn), std::string::npos) << fn;
  }
  EXPECT_EQ(build_help("visual"), out);
}

TEST(HelpTest, OverviewListsHelpViz) {
  EXPECT_NE(build_help().find("help viz"), std::string::npos);
}

}  // namespace

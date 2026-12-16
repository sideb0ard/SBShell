// cppcheck-suppress-file syntaxError
//
// global_env is used from several threads at once: the eval thread defines
// variables, the process thread reads (and updates) them while running
// patterns and computations, and the audio thread reads generator names for
// `ps` and the websocket UI. These tests hammer an Environment from several
// threads; under ThreadSanitizer they report any unsynchronised access.
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <future>
#include <map>
#include <memory>
#include <string>
#include <thread>

#include "interpreter/object.hpp"

namespace {

class FakeCloud : public object::SoundGenerator {
 public:
  explicit FakeCloud(int id) {
    soundgen_id_ = id;
  }
  object::ObjectType Type() override {
    return object::CLOUD_OBJ;
  }
  std::string Inspect() override {
    return "fake cloud";
  }
};

TEST(EnvironmentThreadTest, ConcurrentDefineReadAndListGenerators) {
  auto env = std::make_shared<object::Environment>();
  constexpr int kVars = 2000;
  constexpr int kGens = 200;
  std::atomic<bool> done{false};
  env->Set("v0", std::make_shared<object::Number>(0));

  // Eval thread: defines lots of variables (forcing rehashes) and generators.
  std::thread writer([&] {
    for (int i = 0; i < kVars; i++) {
      env->Set("v" + std::to_string(i), std::make_shared<object::Number>(i));
      if (i % (kVars / kGens) == 0)
        env->Set("g" + std::to_string(i), std::make_shared<FakeCloud>(i));
    }
    done = true;
  });

  // Audio thread: never waits, keeps its last answer when the lock is busy.
  std::thread lister([&] {
    std::map<int, std::string> by_id;
    std::map<std::string, int> by_name;
    std::string vars;
    size_t last = 0;
    while (!done) {
      env->TryGetSoundGenerators(&by_id, &by_name);
      env->TryDebug(&vars);
      EXPECT_GE(by_id.size(), last);  // only ever grows here
      EXPECT_EQ(by_id.size(), by_name.size());
      last = by_id.size();
    }
  });

  // Eval thread's own listings, which do wait for the lock.
  std::thread eval_lister([&] {
    while (!done) {
      (void)env->GetSoundGeneratorsById();
      (void)env->ListFuncsAndGen();
    }
  });

  // Process thread: a child scope reading and updating globals, the way
  // computations do.
  std::thread process([&] {
    auto child = std::make_shared<object::Environment>(env);
    for (int i = 0; !done; i++) {
      (void)child->Get("v1");
      (void)child->Get("not_defined_anywhere");
      child->Set("v0", std::make_shared<object::Number>(42), /*create=*/false);
      if (i % 64 == 0) (void)env->Debug();  // ps: slow, so only sometimes
    }
  });

  writer.join();
  lister.join();
  eval_lister.join();
  process.join();

  EXPECT_EQ(env->GetSoundGeneratorsById().size(), (size_t)kGens);
  auto v = std::dynamic_pointer_cast<object::Number>(env->Get("v1999"));
  ASSERT_TRUE(v);
  EXPECT_EQ(v->value_, 1999);
}

// A value whose Inspect() blocks until released, so a Debug() call on another
// thread holds the environment's lock for as long as the test wants.
class BlockingValue : public object::Object {
 public:
  std::promise<void> entered;
  std::shared_future<void> release;
  object::ObjectType Type() override {
    return "BLOCKER";
  }
  std::string Inspect() override {
    entered.set_value();
    release.wait();
    return "blocker";
  }
};

TEST(EnvironmentThreadTest, TryFunctionsNeverWaitForTheLock) {
  auto env = std::make_shared<object::Environment>();
  env->Set("c", std::make_shared<FakeCloud>(3));
  std::promise<void> release;
  auto blocker = std::make_shared<BlockingValue>();
  blocker->release = release.get_future().share();
  auto entered = blocker->entered.get_future();
  env->Set("b", blocker);

  std::thread holder([&] { (void)env->Debug(); });  // takes the lock
  entered.wait();  // now inside Debug(), lock held

  std::map<int, std::string> by_id{{99, "stale"}};
  std::map<std::string, int> by_name;
  std::string vars = "last ps";
  auto start = std::chrono::steady_clock::now();
  EXPECT_FALSE(env->TryGetSoundGenerators(&by_id, &by_name));
  EXPECT_FALSE(env->TryDebug(&vars));
  auto waited = std::chrono::steady_clock::now() - start;
  EXPECT_LT(waited, std::chrono::milliseconds(50));
  // On failure the caller's cached values are left as they were.
  EXPECT_EQ(by_id.size(), 1u);
  EXPECT_EQ(by_id[99], "stale");
  EXPECT_EQ(vars, "last ps");

  release.set_value();
  holder.join();

  // Debug() won't block again: the promise is satisfied. Remove the blocker
  // so TryDebug can't hit set_value() twice.
  env->Set("b", std::make_shared<object::Number>(1));
  EXPECT_TRUE(env->TryGetSoundGenerators(&by_id, &by_name));
  ASSERT_EQ(by_id.size(), 1u);
  EXPECT_EQ(by_id[3], "c");
  EXPECT_EQ(by_name["c"], 3);
  EXPECT_TRUE(env->TryDebug(&vars));
  EXPECT_NE(vars.find("b"), std::string::npos);
}

TEST(EnvironmentThreadTest, SetWithoutCreateUpdatesOuterScope) {
  auto global = std::make_shared<object::Environment>();
  global->Set("x", std::make_shared<object::Number>(1));
  auto child = std::make_shared<object::Environment>(global);
  child->Set("x", std::make_shared<object::Number>(7), /*create=*/false);
  auto x = std::dynamic_pointer_cast<object::Number>(global->Get("x"));
  ASSERT_TRUE(x);
  EXPECT_EQ(x->value_, 7);
  EXPECT_EQ(child->Set("nope", std::make_shared<object::Number>(1), false),
            nullptr);
}

TEST(EnvironmentThreadTest, ListFuncsAndGenDoesNotInsertKeys) {
  auto env = std::make_shared<object::Environment>();
  env->Set("a", std::make_shared<object::Number>(1));
  (void)env->ListFuncsAndGen();
  EXPECT_EQ(env->Get("FUNCTION"), nullptr);
  EXPECT_EQ(env->GetSoundGeneratorsByName().size(), 0u);
}

}  // namespace

// cppcheck-suppress-file syntaxError
#include "interpreter/evaluator.hpp"

#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "audio_action_queue.h"
#include "filereader.hpp"
#include "grain_cloud.h"
#include "gtest/gtest.h"
#include "interpreter/lexer.hpp"
#include "interpreter/object.hpp"
#include "interpreter/parser.hpp"
#include "interpreter/token.hpp"
#include "mixer.h"
#include "tsqueue.hpp"

extern Tsqueue<std::unique_ptr<AudioActionItem>> audio_queue;
extern Tsqueue<int> audio_reply_queue;
extern std::unique_ptr<Mixer> global_mixr;

namespace {

struct EvaluatorTest : public ::testing::Test {};

bool TestNumberObject(std::shared_ptr<object::Object> obj, int64_t expected) {
  std::shared_ptr<object::Number> io =
      std::dynamic_pointer_cast<object::Number>(obj);
  if (!io) {
    std::cerr << "NOT AN NUMBER OBJECT\n";
    return false;
  }

  if (io->value_ != expected) {
    std::cerr << "TEST NUMBER OBJECT - val not correct - actual:" << io->value_
              << " // expected:" << expected << std::endl;
    return false;
  }
  return true;
}

bool TestBooleanObject(std::shared_ptr<object::Object> obj, bool expected) {
  std::shared_ptr<object::Boolean> bo =
      std::dynamic_pointer_cast<object::Boolean>(obj);
  if (!bo) return false;

  std::cout << "Testing Boolean! - object val:"
            << (bo->value_ ? "true" : "false")
            << " // Expected:" << (expected ? "true" : "false") << std::endl;
  if (bo->value_ != expected) {
    std::cerr << "TEST BOOLEAN OBJECT - val not correct - actual:"
              << (bo->value_ ? "true" : "false")
              << " // expected:" << (expected ? "true" : "false") << std::endl;
    return false;
  }
  return true;
}

std::shared_ptr<object::Object> TestEval(std::string input) {
  auto lex = std::make_unique<lexer::Lexer>(input);
  auto parsley = std::make_unique<parser::Parser>(std::move(lex));
  EXPECT_FALSE(parsley->CheckErrors());

  auto program = parsley->ParseProgram();
  std::cout << "Program has " << program->statements_.size() << " statements"
            << std::endl;
  auto env = std::make_shared<object::Environment>();
  return evaluator::Eval(program, env);
}

TEST_F(EvaluatorTest, TestNumberExpression) {
  struct TestCase {
    std::string input;
    int64_t expected;
  };
  std::vector<TestCase> tests{{"5", 5},
                              {"10", 10},
                              {"-5", -5},
                              {"-10", -10},
                              {"5 + 5 + 5 + 5 - 10", 10},
                              {"2 * 2 * 2 * 2 * 2", 32},
                              {"-50 + 100 + -50", 0},
                              {"5 * 2 + 10", 20},
                              {"5 + 2 * 10", 25},
                              {"20 + 2 * -10 ", 0},
                              {"50 / 2 * 2 + 10", 60},
                              {"2 * (5 + 10)", 30},
                              {"3 * 3  * 3 + 10", 37},
                              {"3 * (3 * 3) + 10", 37},
                              {"(5 + 10 * 2 + 15 / 3) * 2 + -10", 50}};
  for (auto tt : tests) {
    std::cout << "\nTesting! input: " << tt.input << std::endl;
    auto evaluated = TestEval(tt.input);
    EXPECT_TRUE(TestNumberObject(evaluated, tt.expected));
  }
}

TEST_F(EvaluatorTest, TestString) {
  std::string input = R"("Hello World!")";
  std::shared_ptr<object::Object> evaluated = TestEval(input);
  std::shared_ptr<object::String> sliteral =
      std::dynamic_pointer_cast<object::String>(evaluated);
  if (!sliteral) {
    FAIL() << "Not a StringLiteral - got " << typeid(evaluated).name();
  }
  EXPECT_EQ(sliteral->value_, "Hello World!");
}

TEST_F(EvaluatorTest, TestBooleanExpression) {
  struct TestCase {
    std::string input;
    bool expected;
  };
  std::vector<TestCase> tests{{"true", true},
                              {"false", false},
                              {"1 < 2", true},
                              {"1 > 2", false},
                              {"1 < 1", false},
                              {"1 > 1", false},
                              {"1 == 1", true},
                              {"1 != 1", false},
                              {"1 == 2", false},
                              {"1 != 2", true},
                              {"true == true", true},
                              {"false == false", true},
                              {"true == false", false},
                              {"true != false", true},
                              {"false != true", true},
                              {"(1<2) == true", true},
                              {"(1<2) == false", false},
                              {"(1 > 2) == true", false},
                              {"(1 > 2) == false", true}};
  for (auto tt : tests) {
    std::cout << "\nTesting! input: " << tt.input << std::endl;
    auto evaluated = TestEval(tt.input);
    EXPECT_TRUE(TestBooleanObject(evaluated, tt.expected));
  }
}

TEST_F(EvaluatorTest, TestBangOperator) {
  struct TestCase {
    std::string input;
    bool expected;
  };
  std::vector<TestCase> tests{{"!true", false},   {"!false", true},
                              {"!5", false},      {"!!true", true},
                              {"!!false", false}, {"!!5", true}};
  for (auto tt : tests) {
    std::cout << "\nTesting! input: " << tt.input << std::endl;
    auto evaluated = TestEval(tt.input);
    EXPECT_TRUE(TestBooleanObject(evaluated, tt.expected));
  }
}

TEST_F(EvaluatorTest, TestIfElseExpression) {
  std::cout << "TESYTES" << std::endl;
  struct TestCaseInt {
    std::string input;
    int64_t expected;
  };
  std::vector<TestCaseInt> tests{{"if (true) { 10 }", 10},
                                 {"if (1) { 10 }", 10},
                                 {"if (1 < 2) { 10 }", 10},
                                 {"if (1 > 2) { 10 } else { 20 }", 20},
                                 {"if (1 < 2) { 10 } else { 20 }", 10}};
  for (auto tt : tests) {
    std::cout << "Nout...\n";
    // std::cout << "\nTesting! input: " << tt.input << std::endl;
    // auto evaluated = TestEval(tt.input);

    // EXPECT_TRUE(TestNumberObject(evaluated, tt.expected));
  }

  //////////////////

  std::vector<std::string> nullTests{"if (false) { 10 }", "if (1 > 2) { 10 }"};
  for (auto tt : nullTests) {
    std::cout << "\nTesting! input: " << tt << std::endl;
    std::shared_ptr<object::Object> evaluated = TestEval(tt);
    EXPECT_EQ(evaluated, evaluator::NULLL);
  }
}

TEST_F(EvaluatorTest, TestReturnStatements) {
  struct TestCase {
    std::string input;
    int64_t expected;
  };
  std::vector<TestCase> tests{
      {"return 10;", 10},
      {"return 10; 9;", 10},
      {"return 2 * 5; 9;", 10},
      {"9; return 2 * 5; 9", 10},
      {"if (10 > 1) { if (10 > 1) { return 10;} } return 1;}", 10}};
  for (auto tt : tests) {
    std::cout << "\nTesting! input: " << tt.input << std::endl;
    auto evaluated = TestEval(tt.input);
    EXPECT_TRUE(TestNumberObject(evaluated, tt.expected));
  }
}

TEST_F(EvaluatorTest, TestErrorHandling) {
  struct TestCase {
    std::string input;
    std::string expected;
  };
  // Note: NUMBER + BOOLEAN now does implicit coercion, so those tests removed
  std::vector<TestCase> tests{
      {"-true", "unknown operator: -BOOLEAN"},
      {"foobar", "identifier not found: foobar"},
      {R"("hello" - "world")", "unknown operator: STRING - STRING"}};

  for (auto tt : tests) {
    std::cout << "Testing input:" << tt.input << std::endl;
    auto evaluated = TestEval(tt.input);
    std::shared_ptr<object::Error> err_obj =
        std::dynamic_pointer_cast<object::Error>(evaluated);
    EXPECT_TRUE(err_obj);
    if (!err_obj) {
      std::cerr << "No Error object returned. Got " << typeid(evaluated).name()
                << "\n\n";
      continue;
    }
    EXPECT_EQ(err_obj->message_, tt.expected);
  }
}

TEST_F(EvaluatorTest, TestLetStatements) {
  struct TestCase {
    std::string input;
    int64_t expected;
  };
  std::vector<TestCase> tests{
      {"let a = 5; a;", 5},
      {"let a = 5 * 5; a;", 25},
      {"let a = 5; let b = a; b;", 5},
      {"let a = 5; let b = a; let c = a + b + 5; c;", 15}};

  for (auto tt : tests) {
    EXPECT_TRUE(TestNumberObject(TestEval(tt.input), tt.expected));
  }
}

TEST_F(EvaluatorTest, TestFunctionObject) {
  auto input = "fn(x) { x + 2; };";
  auto evaluated = TestEval(input);
  std::shared_ptr<object::Function> fn =
      std::dynamic_pointer_cast<object::Function>(evaluated);
  EXPECT_TRUE(fn);
  if (!fn) {
    FAIL() << "Object is not a function. Got " << typeid(evaluated).name()
           << "\n\n";
  }
  EXPECT_EQ(fn->parameters_.size(), 1);
  EXPECT_EQ(fn->parameters_[0]->String(), "x");
  EXPECT_EQ(fn->body_->String(), "(x+2)\n");
}

TEST_F(EvaluatorTest, TestFunctionApplication) {
  struct TestCase {
    std::string input;
    int64_t expected;
  };
  std::vector<TestCase> tests{
      {"let identity = fn(x) { x; }; identity(5);", 5},
      {"let identity = fn(x) { return x; }; identity(5);", 5},
      {"let add = fn(x,y) { x + y; }; add(5,5);", 10},
      {"let add = fn(x, y) { x + y; }; add(5 + 5, add(5,5));", 20},
      {"fn(x) {x;}(5)", 5}};

  for (auto tt : tests) {
    EXPECT_TRUE(TestNumberObject(TestEval(tt.input), tt.expected));
  }
}

TEST_F(EvaluatorTest, TestClosures) {
  auto input = R"(let newAdder = fn(x) {
  fn(y) { x + y; };
};

 let addTwo = newAdder(2);
 addTwo(2);)";

  TestNumberObject(TestEval(input), 4);
}

TEST_F(EvaluatorTest, TestStringConcatentation) {
  auto input = R"("Hello" + " " + "World!")";
  std::shared_ptr<object::Object> evaluated = TestEval(input);
  std::shared_ptr<object::String> str_obj =
      std::dynamic_pointer_cast<object::String>(evaluated);
  if (!str_obj) {
    FAIL() << "Object is not a String. Got " << typeid(evaluated).name()
           << "\n\n";
  }

  EXPECT_EQ(str_obj->value_, "Hello World!");
}

TEST_F(EvaluatorTest, TestInBuiltFunctions) {
  struct TestCaseInt {
    std::string input;
    int64_t expected;
  };
  std::vector<TestCaseInt> tests{
      {R"(len(""))", 0}, {R"(len("four"))", 4}, {R"(len("hello wurld"))", 11}};
  for (auto &tt : tests) {
    EXPECT_TRUE(TestNumberObject(TestEval(tt.input), tt.expected));
  }
}

TEST_F(EvaluatorTest, TestArrayLiterals) {
  auto input = "[1, 2 * 2, 3 + 3]";
  std::shared_ptr<object::Object> evaluated = TestEval(input);
  std::shared_ptr<object::Array> array_obj =
      std::dynamic_pointer_cast<object::Array>(evaluated);
  if (!array_obj) {
    FAIL() << "Object is not an Array. Got " << typeid(evaluated).name()
           << "\n\n";
  }

  ASSERT_EQ(array_obj->elements_.size(), 3);

  EXPECT_TRUE(TestNumberObject(array_obj->elements_[0], 1));
  EXPECT_TRUE(TestNumberObject(array_obj->elements_[1], 4));
  EXPECT_TRUE(TestNumberObject(array_obj->elements_[2], 6));
}

TEST_F(EvaluatorTest, TestArrayIndexExpressions) {
  struct TestCase {
    std::string input;
    int64_t expected;
  };
  std::vector<TestCase> tests{
      {"[1, 2, 3][0]", 1},
      {"[1, 2, 3][1]", 2},
      {"[1, 2, 3][2]", 3},
      {"let i = 0; [1][i];", 1},
      {"[1, 2, 3][1 + 1]", 3},
      {"let myArray = [1, 2, 3]; myArray[2];", 3},
      {"let myArray = [1, 2, 3]; myArray[0] + myArray[1] + myArray[2];", 6},
      {"let myArray = [1, 2, 3]; let i = myArray[0]; myArray[i]", 2}};

  for (auto &tt : tests) {
    auto evaluated = TestEval(tt.input);
    EXPECT_TRUE(TestNumberObject(evaluated, tt.expected));
  }

  std::vector<std::string> nullTests{"[1, 2, 3][3]", "[1, 2, 3][-1]"};
  for (auto tt : nullTests) {
    std::cout << "\nTesting! input: " << tt << std::endl;
    auto evaluated = TestEval(tt);
    EXPECT_EQ(evaluated, evaluator::NULLL);
  }
}

TEST_F(EvaluatorTest, TestBuiltInFunctions) {
  struct TestCase {
    std::string input;
    int64_t expected;
  };
  std::vector<TestCase> tests{
      {R"(len(""))", 0},
      {R"(len("four"))", 4},
      {R"(len("hello world"))", 11},
      {R"(len([1, 2, 3]))", 3},
      {R"(len([]))", 0},
      {R"(head([1, 2, 3]))", 1},
      {R"(last([1, 2, 3]))", 3},
  };

  for (auto &tt : tests) {
    auto evaluated = TestEval(tt.input);
    EXPECT_TRUE(TestNumberObject(evaluated, tt.expected));
  }

  /////
  /////////////////////////////

  struct TestCaseString {
    std::string input;
    std::string expected;
  };

  std::vector<TestCaseString> teststrings{
      {R"(len(1))", "argument to `len` not supported, got NUMBER"},
      {R"(len("one", "two"))",
       "Too many arguments for len - can only accept one"},
      {R"(head(1))", "argument to `head` must be an array - got NUMBER"},
      {R"(last(1))", "argument to `last` must be an array - got NUMBER"},
      {R"(push(1, 1))", "argument to `push` must be an array - got NUMBER"},
  };

  for (auto &tt : teststrings) {
    auto evaluated = TestEval(tt.input);
    std::shared_ptr<object::Error> err_obj =
        std::dynamic_pointer_cast<object::Error>(evaluated);
    if (!err_obj)
      FAIL() << "Object is not Error - got " << typeid(evaluated).name();

    EXPECT_EQ(tt.expected, err_obj->message_);
  }

  ////////////////////////////

  struct TestCaseArray {
    std::string input;
    std::vector<int64_t> expected;
  };

  std::vector<TestCaseArray> test_arrays{
      {R"(tail([1, 2, 3]))", {2, 3}},
      {R"(push([], 1))", {1}},
  };

  for (auto &tt : test_arrays) {
    auto evaluated = TestEval(tt.input);
    std::shared_ptr<object::Array> arr_obj =
        std::dynamic_pointer_cast<object::Array>(evaluated);
    if (!arr_obj)
      FAIL() << "Object is not Array - got " << typeid(evaluated).name();

    ASSERT_EQ(tt.expected.size(), arr_obj->elements_.size());
    int elems_size = arr_obj->elements_.size();
    for (int i = 0; i < elems_size; i++)
      TestNumberObject(arr_obj->elements_[i], tt.expected[i]);
  }

  /////////////////////////////

  std::vector<std::string> nullTests{
      R"(head([]))", R"(tail([]))", R"(last([]))",
      // R"(puts("hello", "world!"))",
  };

  for (auto tt : nullTests) {
    std::cout << "\nTesting! input: " << tt << std::endl;
    auto evaluated = TestEval(tt);
    EXPECT_EQ(evaluated, evaluator::NULLL);
  }
}

TEST_F(EvaluatorTest, TestForLoop) {
  struct TestCase {
    std::string input;
    std::string expected;
  };

  // Note: for loop behavior changed - loop iterator 'i' persists and ends at 0
  std::vector<TestCase> tests{
      {R"(let i = 7; let x = 10; for (i = 5; i > 0; --i) { let x = x +
         i; print(x); }; i)",
       "0"},
      {R"(let x = 10; for (i = 5; i > 0; --i) { let x = x + i; print(x); i; }; i;)",
       "ERROR: identifier not found: i"},
      // Note: for loop now returns null, not the last computed value
      {R"(let x = 10; for (i = 5; i > 0; --i) { let x = x + x; print(x); x; })",
       "null"},
  };

  for (auto &tt : tests) {
    std::shared_ptr<object::Object> evaluated = TestEval(tt.input);
    EXPECT_EQ(evaluated->Inspect(), tt.expected);
  }
}

TEST_F(EvaluatorTest, TestHashLiterals) {
  std::string input = R"(let two = "two";
{
    "one": 10 - 9,
    two: 1 + 1,
    "thr" + "ee": 6 / 2,
    4: 4,
    true: 5,
    false: 6
})";

  std::shared_ptr<object::Object> evaluated = TestEval(input);
  std::shared_ptr<object::Hash> hsh =
      std::dynamic_pointer_cast<object::Hash>(evaluated);
  if (!hsh)
    FAIL() << "Object is not a Hash. Got " << typeid(evaluated).name()
           << "\n\n";

  std::map<object::HashKey, int64_t> expected{
      {object::String("one").GetHashKey(), 1},
      {object::String("two").GetHashKey(), 2},
      {object::String("three").GetHashKey(), 3},
      {object::Number(4).GetHashKey(), 4},
      {evaluator::TTRUE->GetHashKey(), 5},
      {evaluator::FFALSE->GetHashKey(), 6},
  };

  if (hsh->pairs_.size() != expected.size()) {
    hsh->Inspect();
    FAIL() << "Hash has wrong num of pairs. Got " << hsh->pairs_.size();
  }

  for (auto &e : expected) {
    auto expected_key = e.first;
    auto expected_value = e.second;

    auto p = hsh->pairs_.find(expected_key);
    if (p == hsh->pairs_.end()) FAIL() << "No pair found for key in pairs...";

    TestNumberObject(p->second.value_, expected_value);
  }
}

TEST_F(EvaluatorTest, TestHashIndexExpression) {
  struct TestCase {
    std::string input;
    int64_t expected;
  };
  std::vector<TestCase> tests{
      {R"({"foo": 5}["foo"])", 5},
      {R"(let key = "foo"; {"foo":
        5}[key])",
       5},
      {R"({5: 5}[5])", 5},
      {R"({true: 5}[true])", 5},
      {R"({false: 5}[false])", 5},
  };

  for (auto &tt : tests) {
    auto evaluated = TestEval(tt.input);
    EXPECT_TRUE(TestNumberObject(evaluated, tt.expected));
  }

  std::vector<std::string> null_tests{
      {R"({}["foo"])"},
      {R"({"foo": 5}["bar"])"},
  };

  for (auto &tt : null_tests) {
    auto evaluated = TestEval(tt);
    EXPECT_EQ(evaluated, evaluator::NULLL);
  }
}

TEST_F(EvaluatorTest, TestIncrementOperators) {
  struct TestCase {
    std::string input;
    int64_t expected;
  };
  std::vector<TestCase> tests{
      {"++3", 4},
      {"--3", 2},
      {"++0", 1},
      {"--0", -1},
      {"let i = 3; --i", 2},
      {"let i = 3; ++i", 4},
  };

  for (auto tt : tests) {
    EXPECT_TRUE(TestNumberObject(TestEval(tt.input), tt.expected));
  }
}

TEST_F(EvaluatorTest, TestLogicalOperators) {
  struct TestCase {
    std::string input;
    int64_t expected;
  };
  std::vector<TestCase> tests{
      {"true && true", true},           {"true && false", false},
      {"false && false", false},        {"false && true", false},
      {"true || true", true},           {"true || false", true},
      {"false || false", false},        {"false || true", true},
      {"10 > 1 && 10 > 2", true},       {"10 < 1 || 10 > 2", true},
      {"10 > 1 && 10 > 12", false},     {"10 < 1 || 10 < 12", true},
      {"true && true && false", false}, {"true && true && true", true},
  };

  for (auto tt : tests) {
    EXPECT_TRUE(TestBooleanObject(TestEval(tt.input), tt.expected));
  }
}

TEST_F(EvaluatorTest, TestEnvironmentLookup) {
  struct TestCase {
    std::string input;
    std::string expected;
  };

  // Note: For loop scoping changed - loop body updates don't affect outer scope
  std::vector<TestCase> tests{
      {R"(let bob = 10; for (i = 0; i < 5; ++i) { bob = bob + i }; bob)", "10"},
      {R"(let x = 10; x = 12; x)", "12"},
  };

  for (auto &tt : tests) {
    std::shared_ptr<object::Object> evaluated = TestEval(tt.input);
    EXPECT_EQ(evaluated->Inspect(), tt.expected);
  }
}
TEST_F(EvaluatorTest, TestParseFuncArgs) {
  struct TestCase {
    std::string input;
    std::string expected;
  };

  std::vector<TestCase> tests{
      {R"(let testfunc = fn(x) { print(x); x }; testfunc(2+1);)", "3"},
      {R"(let testfunc = fn(x) { print(x); x }; testfunc(3-1);)", "2"},
  };

  for (auto &tt : tests) {
    std::shared_ptr<object::Object> evaluated = TestEval(tt.input);
    EXPECT_EQ(evaluated->Inspect(), tt.expected);
  }
}

TEST_F(EvaluatorTest, TestRatiozReturnsRatioTable) {
  EXPECT_TRUE(TestNumberObject(TestEval("len(ratioz());"), 64));
  auto first =
      std::dynamic_pointer_cast<object::Number>(TestEval("ratioz()[0];"));
  ASSERT_TRUE(first);
  EXPECT_DOUBLE_EQ(first->value_, 0.5);
  EXPECT_TRUE(TestNumberObject(TestEval("ratioz()[8];"), 2));
}

// Stand-in sound generator so `set` statements can be evaluated without a
// running mixer.
class FakeSoundGen : public object::SoundGenerator {
 public:
  explicit FakeSoundGen(int id) {
    soundgen_id_ = id;
  }
  object::ObjectType Type() override {
    return "FAKE_SOUNDGEN";
  }
  std::string Inspect() override {
    return "fake";
  }
};

// Evaluates `input` with `dx` bound to a fake sound generator and returns
// the param values that `set` queued for the audio thread.
std::vector<std::string> QueuedSetValues(const std::string &input) {
  while (audio_queue.try_pop()) {
  }
  auto lex = std::make_unique<lexer::Lexer>(input);
  auto parsley = std::make_unique<parser::Parser>(std::move(lex));
  auto program = parsley->ParseProgram();
  auto env = std::make_shared<object::Environment>();
  env->Set("dx", std::make_shared<FakeSoundGen>(0));
  evaluator::Eval(program, env);

  std::vector<std::string> vals;
  while (auto action = audio_queue.try_pop()) {
    vals.push_back(action.value()->param_val);
  }
  return vals;
}

TEST_F(EvaluatorTest, SetWithNumberQueuesUpdate) {
  auto vals = QueuedSetValues("set dx:o2rat 2.5;");
  ASSERT_EQ(vals.size(), 1u);
  EXPECT_EQ(std::stod(vals[0]), 2.5);
}

// set mixer:comp:<param> (comp is a language keyword) and the long form
// mixer:compressor:<param> both reach the mixer as "comp:<param>".
TEST_F(EvaluatorTest, SetMixerCompQueuesMasterCompParam) {
  auto queued = [](const std::string &input) {
    while (audio_queue.try_pop()) {
    }
    auto lex = std::make_unique<lexer::Lexer>(input);
    auto parsley = std::make_unique<parser::Parser>(std::move(lex));
    auto program = parsley->ParseProgram();
    evaluator::Eval(program, std::make_shared<object::Environment>());
    std::vector<std::pair<std::string, std::string>> out;
    while (auto action = audio_queue.try_pop()) {
      out.emplace_back(action.value()->param_name, action.value()->param_val);
    }
    return out;
  };

  auto a = queued("set mixer:comp:threshold -12;");
  ASSERT_EQ(a.size(), 1u);
  EXPECT_EQ(a[0].first, "comp:threshold");
  EXPECT_EQ(std::stod(a[0].second), -12);

  auto b = queued("set mixer:compressor:ratio 4;");
  ASSERT_EQ(b.size(), 1u);
  EXPECT_EQ(b[0].first, "comp:ratio");

  // Other mixer params are unchanged
  auto c = queued("set mixer:delay:fb 40;");
  ASSERT_EQ(c.size(), 1u);
  EXPECT_EQ(c[0].first, "fb");
}

// Regression: an out-of-range index gives null, which used to be sent to
// the audio thread as "null" and crash it (std::stod threw mid-queue).
TEST_F(EvaluatorTest, SetWithNullValueIsSkipped) {
  EXPECT_TRUE(QueuedSetValues("let r = [1, 2]; set dx:o2rat r[2];").empty());
  EXPECT_TRUE(
      QueuedSetValues("let r = [1, 2]; set dx:o2rat r[5] at = 240;").empty());
}

// rand_steps(length, hits): exactly `hits` ones, any step can be picked
// (step 0 used to be impossible), and asking for every step - or more
// steps than exist - must not hang.
TEST_F(EvaluatorTest, RandStepsPlacesExactHits) {
  auto count_ones = [](std::shared_ptr<object::Object> obj, size_t len) {
    auto arr = std::dynamic_pointer_cast<object::Array>(obj);
    EXPECT_TRUE(arr);
    if (!arr) return -1;
    EXPECT_EQ(arr->elements_.size(), len);
    int ones = 0;
    for (auto &e : arr->elements_) {
      ones += std::dynamic_pointer_cast<object::Number>(e)->value_ == 1;
    }
    return ones;
  };
  EXPECT_EQ(count_ones(TestEval("rand_steps(16, 5);"), 16), 5);
  EXPECT_EQ(count_ones(TestEval("rand_steps(8, 8);"), 8), 8);
  EXPECT_EQ(count_ones(TestEval("rand_steps(8, 20);"), 8), 8);
  EXPECT_EQ(count_ones(TestEval("rand_steps(8, 0);"), 8), 0);

  bool step0_hit = false;
  for (int i = 0; i < 200 && !step0_hit; i++) {
    auto arr =
        std::dynamic_pointer_cast<object::Array>(TestEval("rand_steps(8, 1);"));
    step0_hit =
        std::dynamic_pointer_cast<object::Number>(arr->elements_[0])->value_ ==
        1;
  }
  EXPECT_TRUE(step0_hit);
}

// The phasor helpers live in startup.sb; load just that section.
std::shared_ptr<object::Object> EvalWithPhasorHelpers(const std::string &code) {
  std::string path = std::string(__FILE__);
  path = path.substr(0, path.rfind("/tests/")) + "/startup.sb";
  // Cut at the end marker first, then strip comments the way Sbsh does
  // when it loads a file.
  std::ifstream in(path);
  std::stringstream buf;
  buf << in.rdbuf();
  std::string src = buf.str();
  auto end = src.find("# --- end phasor helpers");
  EXPECT_NE(end, std::string::npos) << "phasor helpers not found in " << path;
  std::string section_path = testing::TempDir() + "phasor_helpers.sb";
  std::ofstream(section_path) << src.substr(0, end);
  return TestEval(ReadFileContents(section_path) + "\n" + code);
}

// Runs a 1-bar ramp (0 -> 1 over 3840 ticks) for `bars` bars through
// sub(ramp, rate), counting wraps after the first (warm-up) bar.
std::string CountWraps(const std::string &make_sub, const std::string &rate,
                       int bars) {
  return "let sub = " + make_sub +
         "; let trig = wrap_trigger(); let hits = 0;"
         "for (let b = 0; b < " +
         std::to_string(bars + 1) +
         "; b++) {"
         "  for (let i = 0; i < 3840; i++) {"
         "    let t = trig(sub(i / 3840, " +
         rate +
         "));"
         "    if (b > 0) { if (t) { hits = hits + 1; } }"
         "  }"
         "}"
         "hits;";
}

TEST_F(EvaluatorTest, RampRateMultipliesSpeed) {
  EXPECT_TRUE(TestNumberObject(
      EvalWithPhasorHelpers(CountWraps("ramp_rate()", "3", 1)), 3));
  EXPECT_TRUE(TestNumberObject(
      EvalWithPhasorHelpers(CountWraps("ramp_rate()", "8/3", 3)), 8));
  EXPECT_TRUE(TestNumberObject(
      EvalWithPhasorHelpers(CountWraps("ramp_rate()", "0.5", 2)), 1));
}

// Old tracks use ramp_div_factory, whose ratio divides the speed.
TEST_F(EvaluatorTest, RampDivFactoryAliasKeepsOldBehaviour) {
  EXPECT_TRUE(TestNumberObject(
      EvalWithPhasorHelpers(CountWraps("ramp_div_factory()", "1/3", 1)), 3));
  EXPECT_TRUE(TestNumberObject(
      EvalWithPhasorHelpers(CountWraps("ramp_div_factory()", "3/8", 3)), 8));
  EXPECT_TRUE(TestBooleanObject(
      EvalWithPhasorHelpers("ramp2trigger_factory == wrap_trigger;"), true));
}

// The help example runs the ramps at 32 steps per bar instead of every tick.
// The FM ramp (out_sig3) must trigger the same number of times either way.
TEST_F(EvaluatorTest, CoarseStepsGiveSameTriggersAsEveryTick) {
  auto fm_hits = [](int steps) {
    std::string n = std::to_string(steps);
    return EvalWithPhasorHelpers(
        "let sub1 = ramp_rate(); let sub2 = ramp_rate(); let sub3 = "
        "ramp_rate();"
        "let hit3 = wrap_trigger(); let hits = 0;"
        "for (let b = 0; b < 4; b++) {"
        "  for (let i = 0; i < " +
        n +
        "; i++) {"
        "    let r = i / " +
        n +
        ";"
        "    let s1 = sub1(r, 8/3);"
        "    let s2 = sub2(r, 5);"
        "    let t = hit3(sub3(s1, 1 + 4 * s2));"
        "    if (b > 0) { if (t) { hits = hits + 1; } }"
        "  }"
        "}"
        "hits;");
  };
  auto fine = std::dynamic_pointer_cast<object::Number>(fm_hits(3840));
  auto coarse = std::dynamic_pointer_cast<object::Number>(fm_hits(32));
  ASSERT_TRUE(fine && coarse);
  std::cout << "FM triggers over 3 bars: every tick " << fine->value_
            << ", 32 steps " << coarse->value_ << "\n";
  EXPECT_NEAR(coarse->value_, fine->value_, 1);
}

std::string ParseOutput(const std::string &input) {
  testing::internal::CaptureStdout();
  auto lex = std::make_shared<lexer::Lexer>(input);
  auto parsley = std::make_unique<parser::Parser>(lex);
  parsley->ParseProgram();
  return testing::internal::GetCapturedStdout();
}

TEST_F(EvaluatorTest, ProcessWithoutHashSuggestsFix) {
  std::string out = ParseOutput("p10 my_comp;");
  EXPECT_NE(out.find("did you mean: p10 # my_comp;"), std::string::npos) << out;

  out = ParseOutput("p3 99;");
  EXPECT_NE(out.find("p3 needs '#', '$' or '<'"), std::string::npos) << out;
  EXPECT_NE(out.find("got '99'"), std::string::npos) << out;

  // Valid forms print no error.
  EXPECT_EQ(ParseOutput("p1 # my_comp;").find("Error"), std::string::npos);
  EXPECT_EQ(ParseOutput("p1 $ \"bd*4\";").find("Error"), std::string::npos);
}

TEST_F(EvaluatorTest, CloudCreatesGrainCloudGenerator) {
  while (audio_queue.try_pop()) {
  }
  audio_reply_queue.push(7);  // stand in for the mixer's ADD reply
  auto lex = std::make_unique<lexer::Lexer>(
      "let c = cloud(drones/no_such_file.aiff);");
  auto parsley = std::make_unique<parser::Parser>(std::move(lex));
  auto program = parsley->ParseProgram();
  auto env = std::make_shared<object::Environment>();
  evaluator::Eval(program, env);

  auto action = audio_queue.try_pop();
  ASSERT_TRUE(action.has_value());
  EXPECT_EQ(action.value()->type, AudioAction::ADD);
  EXPECT_EQ(action.value()->soundgenerator_type, CLOUD_TYPE);
  EXPECT_EQ(action.value()->filepath, "drones/no_such_file.aiff");
  ASSERT_NE(action.value()->sg, nullptr);
  EXPECT_EQ(action.value()->sg->type, CLOUD_TYPE);

  auto c = env->Get("c");
  ASSERT_NE(c, nullptr);
  EXPECT_STREQ(c->Type().c_str(), object::CLOUD_OBJ);
  EXPECT_TRUE(object::IsSoundGenerator(c->Type()));
}

TEST_F(EvaluatorTest, AddBufRefusesThirdCloudSampleBeforeLoadingIt) {
  while (audio_queue.try_pop()) {
  }
  // add_buf checks the mixer knows the generator: give it one with id 0.
  global_mixr = std::make_unique<Mixer>();
  global_mixr->AddSoundGenerator(std::make_unique<SBAudio::GrainCloud>(
      std::make_unique<SBAudio::FileBuffer>()));
  // That queued reply 0, which cloud() below takes as its id.

  auto env = std::make_shared<object::Environment>();
  auto run = [&](const std::string &code) {
    auto lex = std::make_unique<lexer::Lexer>(code);
    auto parsley = std::make_unique<parser::Parser>(std::move(lex));
    auto program = parsley->ParseProgram();
    return evaluator::Eval(program, env);
  };
  run("let c = cloud(drones/no_such_file.aiff);");
  auto add = audio_queue.try_pop();
  ASSERT_TRUE(add.has_value());
  EXPECT_EQ(add.value()->type, AudioAction::ADD);

  run("add_buf(c, \"drones/no_such_b.aiff\");");
  auto second = audio_queue.try_pop();
  ASSERT_TRUE(second.has_value());
  EXPECT_EQ(second.value()->type, AudioAction::ADD_BUFFER);
  EXPECT_NE(second.value()->fb, nullptr);

  // The third is refused here, on the interpreter thread: nothing reaches
  // the audio thread, so it never has a buffer to throw away.
  auto result = run("add_buf(c, \"drones/no_such_c.aiff\");");
  ASSERT_NE(result, nullptr);
  EXPECT_EQ(result->Type(), "ERROR");
  EXPECT_NE(result->Inspect().find("at most 2 samples"), std::string::npos)
      << result->Inspect();
  EXPECT_FALSE(audio_queue.try_pop().has_value());

  global_mixr.reset();
}

TEST_F(EvaluatorTest, SetBufParamUsesBufIdNotFxSlot) {
  while (audio_queue.try_pop()) {
  }
  auto lex = std::make_unique<lexer::Lexer>("set dx:buf[1]:pos 40;");
  auto parsley = std::make_unique<parser::Parser>(std::move(lex));
  auto program = parsley->ParseProgram();
  auto env = std::make_shared<object::Environment>();
  env->Set("dx", std::make_shared<FakeSoundGen>(0));
  evaluator::Eval(program, env);

  auto action = audio_queue.try_pop();
  ASSERT_TRUE(action.has_value());
  EXPECT_EQ(action.value()->buf_id, 1);
  EXPECT_EQ(action.value()->fx_id, -1);
  EXPECT_EQ(action.value()->param_name, "pos");
}

}  // namespace

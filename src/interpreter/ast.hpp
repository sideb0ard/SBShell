#pragma once

#include <defjams.h>

#include <interpreter/token.hpp>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

using ::token::Token;

namespace ast {

class BlockStatement;

enum class TimingEventType {
  MIDI_TICK,
  THIRTYSECOND,
  TWENTYFOURTH,
  SIXTEENTH,
  TWELTH,
  EIGHTH,
  SIXTH,
  QUARTER,
  THIRD,
  BAR,
};

/////////////////// NODE /////////////////

class Node {
 public:
  Node() = default;
  explicit Node(Token toke) : token_{toke} {}
  virtual ~Node() = default;
  virtual std::string TokenLiteral() const {
    return token_.literal_;
  }
  virtual std::string String() const = 0;

 public:
  Token token_;
};

/////////////////// EXPRESSIONS

class Expression : public Node {
 public:
  Expression() {}
  explicit Expression(Token token) : Node{token} {}
};

class Identifier : public Expression {
 public:
  Identifier() {}
  Identifier(Token token, std::string val) : Expression{token}, value_{val} {}
  std::string String() const override;
  std::string value_;
};

class NumberLiteral : public Expression {
 public:
  NumberLiteral() {}
  explicit NumberLiteral(Token token) : Expression{token} {}
  NumberLiteral(Token token, double val) : Expression{token}, value_{val} {}
  std::string String() const override;

 public:
  double value_{0};
};

class StringLiteral : public Expression {
 public:
  StringLiteral(Token token, std::string val)
      : Expression{token}, value_{val} {}
  std::string String() const override {
    return value_;
  }

 public:
  std::string value_;
};

class BooleanExpression : public Expression {
 public:
  BooleanExpression() {}
  explicit BooleanExpression(Token token) : Expression{token} {}
  BooleanExpression(Token token, bool val) : Expression{token}, value_{val} {}
  std::string String() const override;

 public:
  bool value_{false};
};

class NullLiteral : public Expression {
 public:
  explicit NullLiteral(Token token) : Expression{token} {}
  std::string String() const override {
    return "NULL";
  }
};

class BitOpExpression : public Expression {
 public:
  explicit BitOpExpression(Token toke) : Expression(toke) {}
  std::string String() const override;

 public:
  std::string value_;
};

class PrefixExpression : public Expression {
 public:
  PrefixExpression() {}
  explicit PrefixExpression(Token token) : Expression{token} {}
  PrefixExpression(Token token, std::string op)
      : Expression{token}, operator_{op} {}
  std::string String() const override;

 public:
  std::string operator_;
  std::shared_ptr<Expression> right_;
};

class InfixExpression : public Expression {
 public:
  InfixExpression() {}
  explicit InfixExpression(Token token) : Expression{token} {}
  InfixExpression(Token token, std::string op, std::shared_ptr<Expression> left)
      : Expression{token}, operator_{op}, left_{left} {}
  std::string String() const override;

 public:
  std::string operator_;
  std::shared_ptr<Expression> left_;
  std::shared_ptr<Expression> right_;
};

class PostfixExpression : public Expression {
 public:
  PostfixExpression() {}
  explicit PostfixExpression(Token token) : Expression{token} {}
  PostfixExpression(Token token, std::string op)
      : Expression{token}, operator_{op} {}
  std::string String() const override;

 public:
  std::string operator_;
  std::shared_ptr<Expression> left_;
};

class EveryExpression : public Expression {
 public:
  EveryExpression() {}
  explicit EveryExpression(Token token) : Expression{token} {}
  std::string String() const override;

 public:
  ast::TimingEventType event_type_{ast::TimingEventType::MIDI_TICK};
  int64_t frequency_{0};
  std::shared_ptr<BlockStatement> body_;
};

class FunctionLiteral : public Expression {
 public:
  FunctionLiteral() {}
  explicit FunctionLiteral(Token token) : Expression{token} {}

  std::string String() const override;

 public:
  std::vector<std::shared_ptr<Identifier>> parameters_;
  std::shared_ptr<BlockStatement> body_{nullptr};
};

class PhasorLiteral : public Expression {
 public:
  PhasorLiteral() {}
  explicit PhasorLiteral(Token token) : Expression{token} {}

  std::string String() const override;

 public:
  std::shared_ptr<Expression> frequency_{nullptr};
};

class ComputationLiteral : public Expression {
 public:
  ComputationLiteral() {}
  explicit ComputationLiteral(Token token) : Expression{token} {}

  std::string String() const override;

 public:
  std::vector<std::shared_ptr<Identifier>> parameters_;
  std::shared_ptr<BlockStatement> setup_{nullptr};
  std::shared_ptr<BlockStatement> run_{nullptr};
  std::shared_ptr<BlockStatement> signal_generator_{nullptr};
};

class PatternExpression : public Expression {
 public:
  PatternExpression() {}
  explicit PatternExpression(Token token) : Expression{token} {}
  std::string String() const override;

 public:
  std::string string_pattern{};
};

class MidiArrayExpression : public Expression {
 public:
  MidiArrayExpression() {}
  explicit MidiArrayExpression(Token token) : Expression{token} {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> elements_;
};

class SynthExpression : public Expression {
 public:
  SynthExpression() {}
  explicit SynthExpression(Token token) : Expression{token} {}
  std::string String() const override;

 public:
  std::string sample_path_{};  // used in digi synth
};

class StepSequencerExpression : public Expression {
 public:
  StepSequencerExpression() {}
  explicit StepSequencerExpression(Token token) : Expression{token} {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> sequence_{nullptr};
};

class SynthPresetExpression : public Expression {
 public:
  SynthPresetExpression() {}
  explicit SynthPresetExpression(Token token) : Expression{token} {}
  std::string String() const override;
};

class SynthLoadExpression : public Expression {
 public:
  SynthLoadExpression() {}
  explicit SynthLoadExpression(Token token) : Expression{token} {}
  std::string String() const override;

 public:
  std::string preset_name_;
};

class SynthSaveExpression : public Expression {
 public:
  SynthSaveExpression() {}
  explicit SynthSaveExpression(Token token) : Expression{token} {}
  std::string String() const override;

 public:
  std::string preset_name_;
};

class SampleExpression : public Expression {
 public:
  SampleExpression() {}
  explicit SampleExpression(Token token) : Expression{token} {}
  std::string String() const override;

 public:
  std::string path_;
};

class GranularExpression : public Expression {
 public:
  GranularExpression() {}
  explicit GranularExpression(Token token) : Expression{token} {}
  std::string String() const override;

 public:
  std::string path_;
  int loop_mode_{0};  // 0 is loop, 1 is static grain, 2 is granular wash
};

class CloudExpression : public Expression {
 public:
  CloudExpression() {}
  explicit CloudExpression(Token token) : Expression{token} {}
  std::string String() const override {
    return "CLOUD";
  }
  std::string path_;
};

class ImageSounderExpression : public Expression {
 public:
  ImageSounderExpression() {}
  explicit ImageSounderExpression(Token token) : Expression{token} {}
  std::string String() const override {
    return "IMAGESOUNDER";
  }
  std::string path_;
};

class CallExpression : public Expression {
 public:
  CallExpression() {}
  CallExpression(Token token, std::shared_ptr<Expression> func)
      : Expression{token}, function_{func} {}

  std::string String() const override;

 public:
  std::shared_ptr<Expression> function_{nullptr};
  std::vector<std::shared_ptr<Expression>> arguments_;
};

class ArrayLiteral : public Expression {
 public:
  ArrayLiteral() {}
  explicit ArrayLiteral(Token token) : Expression{token} {}
  ArrayLiteral(Token token, std::vector<std::shared_ptr<Expression>> elements)
      : Expression{token}, elements_{elements} {}

  std::string String() const override;

 public:
  std::vector<std::shared_ptr<Expression>> elements_;
};

class HashLiteral : public Expression {
 public:
  HashLiteral() {}
  explicit HashLiteral(Token token) : Expression{token} {}

  std::string String() const override;

 public:
  std::unordered_map<std::shared_ptr<Expression>, std::shared_ptr<Expression>>
      pairs_;
};

class IndexExpression : public Expression {
 public:
  IndexExpression() {}
  IndexExpression(Token token, std::shared_ptr<Expression> left)
      : Expression{token}, left_{left} {}
  IndexExpression(Token token, std::shared_ptr<Expression> left,
                  std::shared_ptr<Expression> index)
      : Expression{token}, left_{left}, index_{index} {}

  std::string String() const override;

 public:
  std::shared_ptr<Expression> left_{nullptr};
  std::shared_ptr<Expression> index_{nullptr};

  std::shared_ptr<Expression> new_value_{nullptr};
};

class PatternFunctionExpression : public Expression {
 public:
  explicit PatternFunctionExpression(Token token) : Expression{token} {}
  std::string String() const override;

 public:
  std::vector<std::shared_ptr<Expression>> arguments_;
};

class AtExpression : public Expression {
 public:
  explicit AtExpression(Token toke) : Expression(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> midi_ticks_from_now{nullptr};
};

class DurationExpression : public Expression {
 public:
  explicit DurationExpression(Token toke) : Expression(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> duration_val{nullptr};
};

class VelocityExpression : public Expression {
 public:
  explicit VelocityExpression(Token toke) : Expression(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> velocity_val{nullptr};
};

class RowExpression : public Expression {
 public:
  explicit RowExpression(Token toke) : Expression(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> row_val{nullptr};
};

///////////////////////////////////////////////////////////////
//////////////////////// STATEMENTS............. //////////////

class Statement : public Node {
 public:
  explicit Statement(Token toke) : Node{toke} {};
};

class BreakStatement : public Statement {
 public:
  explicit BreakStatement(Token toke) : Statement(toke) {}
  std::string String() const override;
};

class LetStatement : public Statement {
 public:
  explicit LetStatement(Token toke) : Statement(toke) {}
  std::string String() const override;
  bool is_new_item{false};

 public:
  std::shared_ptr<Identifier> name_{nullptr};
  std::shared_ptr<Expression> value_{nullptr};
};

class ReturnStatement : public Statement {
 public:
  explicit ReturnStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> return_value_{nullptr};
};

class ProcessSetStatement : public Statement {
 public:
  explicit ProcessSetStatement(Token token);
  std::string String() const override;

 public:
  int mixer_process_id_{-1};
  std::string param_;
  std::shared_ptr<Expression> value_{nullptr};
};

class ProcessStatement : public Statement {
 public:
  explicit ProcessStatement(Token token);
  std::string String() const override;

 public:
  int mixer_process_id_{-1};

  ProcessType type_;

  // TidalPattern Params
  TidalPatternTargetType tidal_target_type_;
  std::vector<std::string> tidal_targets_;
  std::shared_ptr<Expression> tidal_pattern_;
  std::vector<std::shared_ptr<Expression>> tidal_functions_;

  // Computation Params
  std::shared_ptr<Expression> computation_name_;

  // Modulator Params
  ModulatorTimerType mod_timer_type_;
  std::shared_ptr<Expression> mod_loop_len_{nullptr};
  std::shared_ptr<Expression> mod_pattern_{nullptr};
  std::string mod_command_;
};

class ExpressionStatement : public Statement {
 public:
  explicit ExpressionStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> expression_{nullptr};
};

class BlockStatement : public Statement {
 public:
  explicit BlockStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::vector<std::shared_ptr<Statement>> statements_;
};

class ForStatement : public Statement {
 public:
  explicit ForStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Statement> initialization_{nullptr};
  std::shared_ptr<Expression> termination_{nullptr};
  std::shared_ptr<Statement> increment_{nullptr};

  std::shared_ptr<BlockStatement> body_;
};

class IfStatement : public Statement {
 public:
  explicit IfStatement(Token token) : Statement{token} {}

  std::string String() const override;

 public:
  std::shared_ptr<Expression> condition_;
  std::shared_ptr<BlockStatement> consequence_;
  std::shared_ptr<BlockStatement> alternative_;
};

class SetStatement : public Statement {
 public:
  explicit SetStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> target_{nullptr};
  std::string process_id_;  // not always used.
  std::string param_;
  std::shared_ptr<Expression> value_{nullptr};
  std::shared_ptr<Expression> when_{nullptr};
  // std::string value_;

  int fx_num_ = -1;
  std::shared_ptr<Expression> buf_idx_expr_{
      nullptr};  // set when buf[expr]:param

  bool is_xfader_component_{false};
  bool is_global_send_{false};
  bool is_master_comp_{false};  // set mixer:comp:<param>
  int mixer_fx_num_ = -1;
};

class LsStatement : public Statement {
 public:
  explicit LsStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> path_;
};

class HelpStatement : public Statement {
 public:
  explicit HelpStatement(Token toke) : Statement(toke) {}
  std::string String() const override {
    return "help";
  }

 public:
  std::string topic_;  // empty = overview; e.g. "looper", "functions"
};

class StrategyStatement : public Statement {
 public:
  explicit StrategyStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> path_;
};

class BpmStatement : public Statement {
 public:
  explicit BpmStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> bpm_val_;
};

class InfoStatement : public Statement {
 public:
  explicit InfoStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> soundgen_identifier_;
};

class PlayStatement : public Statement {
 public:
  explicit PlayStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::string path_;
};

class PsStatement : public Statement {
 public:
  explicit PsStatement(Token toke) : Statement(toke) {}
  std::string String() const override;
  bool all_{false};
};

class VolumeStatement : public Statement {
 public:
  explicit VolumeStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> target_{nullptr};
  std::shared_ptr<Expression> value_{nullptr};
};

class PanStatement : public Statement {
 public:
  explicit PanStatement(Token toke) : Statement(toke) {}
  std::string String() const override;

 public:
  std::shared_ptr<Expression> target_{nullptr};
  std::shared_ptr<Expression> value_{nullptr};
};

// ROOT //////////////////////

class Program : public Node {
 public:
  Program() = default;
  std::string TokenLiteral() const override;
  std::string String() const override;

 public:
  std::vector<std::shared_ptr<Statement>> statements_;
};

}  // namespace ast

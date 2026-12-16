#include <defjams.h>

#include <interpreter/parser.hpp>
#include <iostream>
#include <memory>
#include <optional>
#include <pattern_functions.hpp>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace parser {

namespace {
// TOOD - remove - hacky for debugging
std::unordered_map<Precedence, int> precedence_value{
    {Precedence::_, 0},
    {Precedence::LOWEST, 1},
    {Precedence::LOGICALANDOR, 2},
    {Precedence::BITWISEOR, 3},
    {Precedence::BITWISEXOR, 4},
    {Precedence::BITWISEAND, 5},
    {Precedence::EQUALS, 6},
    {Precedence::LESSGREATER, 7},
    {Precedence::BITSHIFT, 8},
    {Precedence::SUM, 9},
    {Precedence::PRODUCT, 10},
    {Precedence::PREFIX, 11},
    {Precedence::POSTFIX, 12},
    {Precedence::CALL, 13},
    {Precedence::INDEX, 14},
};
}  // namespace

Parser::Parser(std::shared_ptr<lexer::Lexer> lexer) : lexer_{lexer} {
  NextToken();
  NextToken();
}

std::shared_ptr<ast::Program> Parser::ParseProgram() {
  std::shared_ptr<ast::Program> program = std::make_shared<ast::Program>();

  while (cur_token_.type_ != token::SLANG_EOFF) {
    std::shared_ptr<ast::Statement> stmt = ParseStatement();
    if (stmt) {
      program->statements_.push_back(stmt);
    }
    NextToken();
  }
  return program;
}

std::shared_ptr<ast::Statement> Parser::ParseStatement() {
  if (cur_token_.type_.compare(token::SLANG_LET) == 0) {
    return ParseLetStatement();
  } else if (cur_token_.type_.compare(token::SLANG_BREAK) == 0)
    return ParseBreakStatement();
  else if (cur_token_.type_.compare(token::SLANG_RETURN) == 0)
    return ParseReturnStatement();
  else if (cur_token_.type_.compare(token::SLANG_LS) == 0)
    return ParseLsStatement();
  else if (cur_token_.type_.compare(token::SLANG_HELP) == 0)
    return ParseHelpStatement();
  else if (cur_token_.type_.compare(token::SLANG_PS) == 0)
    return ParsePsStatement();
  else if (cur_token_.type_.compare(token::SLANG_STRATEGY) == 0)
    return ParseStrategyStatement();
  else if (cur_token_.type_.compare(token::SLANG_FOR) == 0)
    return ParseForStatement();
  else if (cur_token_.type_.compare(token::SLANG_IF) == 0)
    return ParseIfStatement();
  else if (cur_token_.type_.compare(token::SLANG_PAN) == 0)
    return ParsePanStatement();
  else if (cur_token_.type_.compare(token::SLANG_PLAY) == 0)
    return ParsePlayStatement();
  else if (cur_token_.type_.compare(token::SLANG_PROC_ID) == 0)
    return ParseProcessStatement();
  else if (cur_token_.type_.compare(token::SLANG_SET) == 0)
    return ParseSetStatement();
  else if (cur_token_.type_.compare(token::SLANG_VOLUME) == 0)
    return ParseVolumeStatement();
  else if (cur_token_.type_.compare(token::SLANG_BPM) == 0)
    return ParseBpmStatement();
  else if (cur_token_.type_.compare(token::SLANG_INFO) == 0)
    return ParseInfoStatement();
  else {
    return ParseExpressionStatement();
  }
}

std::shared_ptr<ast::LetStatement> Parser::ParseLetStatement() {
  auto stmt = std::make_shared<ast::LetStatement>(cur_token_);
  stmt->is_new_item = true;

  if (!PeekTokenIs(token::SLANG_IDENT) &&
      token::IsKeyword(peek_token_.literal_)) {
    std::cerr
        << "ERROR: '" << peek_token_.literal_
        << "' is a reserved keyword and cannot be used as a variable name\n";
    return nullptr;
  }

  if (!ExpectPeek(token::SLANG_IDENT)) {
    std::cerr << "NO IDENT! - returning nullptr \n";
    return nullptr;
  }

  stmt->name_ =
      std::make_shared<ast::Identifier>(cur_token_, cur_token_.literal_);

  if (!ExpectPeek(token::SLANG_ASSIGN)) {
    std::cerr << "NO ASSIGN! - returning nullopt \n";
    return nullptr;
  }

  NextToken();

  stmt->value_ = ParseExpression(Precedence::LOWEST);

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return stmt;
}

std::shared_ptr<ast::BreakStatement> Parser::ParseBreakStatement() {
  std::shared_ptr<ast::BreakStatement> stmt =
      std::make_shared<ast::BreakStatement>(cur_token_);

  NextToken();

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return stmt;
}

std::shared_ptr<ast::ReturnStatement> Parser::ParseReturnStatement() {
  std::shared_ptr<ast::ReturnStatement> stmt =
      std::make_shared<ast::ReturnStatement>(cur_token_);

  NextToken();

  stmt->return_value_ = ParseExpression(Precedence::LOWEST);

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return stmt;
}

std::shared_ptr<ast::LsStatement> Parser::ParseLsStatement() {
  std::shared_ptr<ast::LsStatement> stmt =
      std::make_shared<ast::LsStatement>(cur_token_);

  // TODO - make a list of paths
  if (!PeekTokenIs(token::SLANG_SEMICOLON)) {
    NextToken();
    stmt->path_ = ParseStringLiteral();
  }

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return stmt;
}

std::shared_ptr<ast::HelpStatement> Parser::ParseHelpStatement() {
  auto stmt = std::make_shared<ast::HelpStatement>(cur_token_);
  // Accept any word token as a topic (drumsynth/wavsynth/etc. are keywords, not
  // IDENT)
  if (!PeekTokenIs(token::SLANG_SEMICOLON) && !PeekTokenIs(token::SLANG_EOFF)) {
    NextToken();
    stmt->topic_ = cur_token_.literal_;
  }
  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();
  return stmt;
}

std::shared_ptr<ast::StrategyStatement> Parser::ParseStrategyStatement() {
  std::shared_ptr<ast::StrategyStatement> stmt =
      std::make_shared<ast::StrategyStatement>(cur_token_);

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return stmt;
}

std::shared_ptr<ast::PlayStatement> Parser::ParsePlayStatement() {
  std::shared_ptr<ast::PlayStatement> stmt =
      std::make_shared<ast::PlayStatement>(cur_token_);

  NextToken();

  std::stringstream ss;
  while (!CurTokenIs(token::SLANG_EOFF) &&
         !CurTokenIs(token::SLANG_SEMICOLON)) {
    ss << cur_token_.literal_;
    NextToken();
  }
  stmt->path_ = ss.str();

  return stmt;
}

std::shared_ptr<ast::Statement> Parser::ParseProcessSetStatement() {
  auto stmt = std::make_shared<ast::ProcessSetStatement>(cur_token_);
  if (!ExpectPeek(token::SLANG_COLON)) {
    std::cerr << "NOT GOT COLON ! Peek token is " << peek_token_ << std::endl;
    return nullptr;
  }

  if (!ExpectPeek(token::SLANG_IDENT) && !ExpectPeek(token::SLANG_DURATION) &&
      !ExpectPeekFxName()) {
    std::cerr << "NOT GOT PARAM ! Peek token is " << peek_token_ << std::endl;
    return nullptr;
  }

  stmt->param_ = cur_token_.literal_;

  NextToken();
  stmt->value_ = ParseExpression(Precedence::LOWEST);

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return stmt;
}

std::shared_ptr<ast::Statement> Parser::ParseSetStatement() {
  std::shared_ptr<ast::SetStatement> stmt =
      std::make_shared<ast::SetStatement>(cur_token_);

  if (ExpectPeek(token::SLANG_IDENT)) {
    stmt->target_ = ParseExpression(Precedence::LOWEST);
  } else if (ExpectPeek(token::SLANG_PROC_ID)) {
    return ParseProcessSetStatement();
  } else {
    std::cerr << "NOT GOT TARGET ! Peek token is " << peek_token_ << std::endl;
    return nullptr;
  }

  if (!ExpectPeek(token::SLANG_COLON)) {
    return nullptr;
  }

  // `comp` is a keyword (compositions), but mixer:comp is the master
  // compressor, so take it here before the normal param checks.
  const bool mixer_comp = stmt->target_->String() == "mixer" &&
                          PeekTokenIs(token::SLANG_COMPUTATION);
  if (mixer_comp) {
    NextToken();
  } else if (!ExpectPeek(token::SLANG_IDENT) &&
             !ExpectPeek(token::SLANG_VOLUME) &&
             !ExpectPeek(token::SLANG_NUMBER) && !ExpectPeekFxName()) {
    std::cerr << "NOT GOT PARAM ! Peek token is " << peek_token_ << std::endl;
    return nullptr;
  }
  if (stmt->target_->String() == "mixer") {
    if (cur_token_.literal_.rfind("delay", 0) == 0) {
      stmt->mixer_fx_num_ = 0;
    } else if (cur_token_.literal_.rfind("reverb", 0) == 0) {
      stmt->mixer_fx_num_ = 1;
    } else if (cur_token_.literal_.rfind("distort", 0) == 0 ||
               cur_token_.literal_.rfind("djeq", 0) == 0 ||
               cur_token_.literal_.rfind("eq", 0) == 0) {
      stmt->mixer_fx_num_ = 2;
    } else if (cur_token_.literal_.rfind("xfader", 0) == 0) {
      stmt->is_xfader_component_ = true;
    } else if (cur_token_.literal_ == "comp" ||
               cur_token_.literal_ == "compressor") {
      stmt->is_master_comp_ = true;
    } else if (cur_token_.literal_ == "grev" ||
               cur_token_.literal_ == "grvfb" ||
               cur_token_.literal_ == "gdly" ||
               cur_token_.literal_ == "gdlfb" || cur_token_.literal_ == "geq" ||
               cur_token_.literal_ == "geqfb") {
      stmt->is_global_send_ = true;
    }
    if (stmt->mixer_fx_num_ == -1 && !stmt->is_xfader_component_ &&
        !stmt->is_global_send_ && !stmt->is_master_comp_) {
      std::cerr << "Needs to be one of [delay, reverb, distort, xfader, comp, "
                   "grev, grvfb, gdly, gdlfb, geq, geqfb] for mixer param."
                << std::endl;
      return nullptr;
    }

    if (!stmt->is_global_send_) {
      if (!ExpectPeek(token::SLANG_COLON)) {
        std::cerr << "NOT GOT COLON ! Peek token is " << peek_token_
                  << std::endl;
        return nullptr;
      }
      NextToken();
    }
  } else if (cur_token_.literal_.rfind("fx", 0) == 0) {
    if (cur_token_.literal_.size() > 2) {
      int fx_num = std::stoi(cur_token_.literal_.substr(2));
      stmt->fx_num_ = fx_num;
      if (!ExpectPeek(token::SLANG_COLON)) {
        std::cerr << "NOT GOT COLON ! Peek token is " << peek_token_
                  << std::endl;
        return nullptr;
      }
      NextToken();
    } else {
      /// std::cerr << "Tried FX - no num!\n";
      return nullptr;
    }
  } else if (cur_token_.type_ == token::SLANG_NUMBER) {
    std::cout << "GOT A NUMBER 4 SAMPLER\n";
    int samp_num = std::stoi(cur_token_.literal_);
    stmt->fx_num_ = samp_num;
    if (!ExpectPeek(token::SLANG_COLON)) {
      std::cerr << "NOT GOT COLON ! Peek token is " << peek_token_ << std::endl;
      return nullptr;
    }
    NextToken();
  } else if (cur_token_.literal_ == "buf" &&
             PeekTokenIs(token::SLANG_LBRACKET)) {
    NextToken();  // cur = [
    NextToken();  // cur = first token of index expression
    stmt->buf_idx_expr_ = ParseExpression(Precedence::LOWEST);
    if (!ExpectPeek(token::SLANG_RBRACKET)) {
      std::cerr << "Expected ] after buf index\n";
      return nullptr;
    }
    if (!ExpectPeek(token::SLANG_COLON)) {
      std::cerr << "Expected : after buf[...]\n";
      return nullptr;
    }
    NextToken();  // cur = param name
  }
  stmt->param_ = cur_token_.literal_;

  NextToken();
  stmt->value_ = ParseExpression(Precedence::LOWEST);

  if (PeekTokenIs(token::SLANG_AT)) {
    NextToken();
    stmt->when_ = ParseAtExpression();
  }
  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return stmt;
}
std::shared_ptr<ast::BpmStatement> Parser::ParseBpmStatement() {
  std::shared_ptr<ast::BpmStatement> stmt =
      std::make_shared<ast::BpmStatement>(cur_token_);

  NextToken();
  stmt->bpm_val_ = ParseExpression(Precedence::LOWEST);
  if (!stmt->bpm_val_) return nullptr;

  return stmt;
}

std::shared_ptr<ast::InfoStatement> Parser::ParseInfoStatement() {
  std::shared_ptr<ast::InfoStatement> stmt =
      std::make_shared<ast::InfoStatement>(cur_token_);

  NextToken();
  stmt->soundgen_identifier_ = ParseExpression(Precedence::LOWEST);
  if (!stmt->soundgen_identifier_) return nullptr;

  return stmt;
}

// bool Parser::ParseSetStatementValue(std::string &value)
//{
//    if (PeekTokenIs(token::SLANG_IDENT) || PeekTokenIs(token::SLANG_NUMBER))
//    {
//        NextToken();
//        value = cur_token_.literal_;
//        return true;
//    }
//    else if (PeekTokenIs(token::SLANG_MINUS))
//    {
//        NextToken();
//        if (PeekTokenIs(token::SLANG_NUMBER))
//        {
//            NextToken();
//            value = "-" + cur_token_.literal_;
//            return true;
//        }
//    }
//    return false;
//}

std::shared_ptr<ast::VolumeStatement> Parser::ParseVolumeStatement() {
  std::shared_ptr<ast::VolumeStatement> stmt =
      std::make_shared<ast::VolumeStatement>(cur_token_);

  if (!ExpectPeek(token::SLANG_IDENT)) {
    return nullptr;
  }
  stmt->target_ = ParseIdentifier();

  NextToken();
  stmt->value_ = ParseExpression(Precedence::LOWEST);
  if (!stmt->value_) return nullptr;

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return stmt;
}

std::shared_ptr<ast::PanStatement> Parser::ParsePanStatement() {
  std::shared_ptr<ast::PanStatement> stmt =
      std::make_shared<ast::PanStatement>(cur_token_);

  if (!ExpectPeek(token::SLANG_IDENT)) {
    return nullptr;
  }
  stmt->target_ = ParseIdentifier();

  NextToken();
  stmt->value_ = ParseExpression(Precedence::LOWEST);
  if (!stmt->value_) return nullptr;

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return stmt;
}

std::shared_ptr<ast::PsStatement> Parser::ParsePsStatement() {
  std::shared_ptr<ast::PsStatement> stmt =
      std::make_shared<ast::PsStatement>(cur_token_);

  if (PeekTokenIs(token::SLANG_IDENT) && peek_token_.literal_ == "all") {
    stmt->all_ = true;
    NextToken();
  }

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return stmt;
}

std::shared_ptr<ast::ForStatement> Parser::ParseForStatement() {
  std::shared_ptr<ast::ForStatement> stmt =
      std::make_shared<ast::ForStatement>(cur_token_);

  if (!ExpectPeek(token::SLANG_LPAREN)) {
    std::cerr << "NO LPAREN! - returning nullptr \n";
    return nullptr;
  }
  NextToken();

  if (CurTokenIs(token::SLANG_SEMICOLON) &&
      PeekTokenIs(token::SLANG_SEMICOLON)) {
    Token empty_token(token::SLANG_SEMICOLON, ";");
    stmt->initialization_ =
        std::make_shared<ast::ExpressionStatement>(empty_token);
    Token true_token(token::SLANG_TRUE, "true");
    stmt->termination_ =
        std::make_shared<ast::BooleanExpression>(true_token, true);
    stmt->increment_ = std::make_shared<ast::ExpressionStatement>(empty_token);
    NextToken();
  } else {
    stmt->initialization_ = ParseStatement();
    NextToken();

    stmt->termination_ = ParseExpression(Precedence::LOWEST);

    if (!ExpectPeek(token::SLANG_SEMICOLON)) {
      std::cerr << "NO SEMICOLON! - returning nullptr \n";
      return nullptr;
    }
    NextToken();

    stmt->increment_ = ParseStatement();
  }

  // Body
  if (!ExpectPeek(token::SLANG_RPAREN)) return nullptr;
  NextToken();

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  stmt->body_ = ParseBlockStatement();
  return stmt;
}

std::shared_ptr<ast::Statement> Parser::ParseExpressionStatement() {
  std::shared_ptr<ast::ExpressionStatement> stmt =
      std::make_shared<ast::ExpressionStatement>(cur_token_);
  stmt->expression_ = ParseExpression(Precedence::LOWEST);

  // if expression_ == IDENTIFIER && PeekToken is ASSIGN
  // convert to Let Statement with is_new_item=false - i.e. assign to
  // existing variable
  auto ident = std::dynamic_pointer_cast<ast::Identifier>(stmt->expression_);
  if (ident) {
    if (PeekTokenIs(token::SLANG_ASSIGN)) {
      NextToken();
      Token let_toke(token::SLANG_LET, "let");
      auto let_stmt = std::make_shared<ast::LetStatement>(let_toke);
      let_stmt->is_new_item = false;
      let_stmt->name_ = ident;

      NextToken();
      let_stmt->value_ = ParseExpression(Precedence::LOWEST);

      if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

      return let_stmt;
    }
  }

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return stmt;
}

bool Parser::CheckErrors() {
  if (errors_.empty()) return false;
  std::cout << "\n======================\nParser had " << errors_.size()
            << " errors\n";
  for (auto e : errors_) std::cout << e << std::endl;
  std::cout << "=======================\n";
  return true;
}

bool Parser::ExpectPeek(token::TokenType t) {
  if (PeekTokenIs(t)) {
    NextToken();
    return true;
  } else {
    PeekError(t);
    return false;
  }
}

bool Parser::ExpectPeekFxName() {
  if (PeekTokenIs(token::SLANG_FX_DELAY) ||
      PeekTokenIs(token::SLANG_FX_REVERB) ||
      PeekTokenIs(token::SLANG_FX_DISTORT) ||
      PeekTokenIs(token::SLANG_FX_LOFI) ||
      PeekTokenIs(token::SLANG_FX_SCULPTOR) ||
      PeekTokenIs(token::SLANG_FX_DIFFUSER) ||
      PeekTokenIs(token::SLANG_FX_MODDELAY) ||
      PeekTokenIs(token::SLANG_FX_COMPRESSOR)) {
    NextToken();
    return true;
  }
  return false;
}

void Parser::NextToken() {
  cur_token_ = peek_token_;
  peek_token_ = lexer_->NextToken();
}

bool Parser::CurTokenIs(token::TokenType t) const {
  if (cur_token_.type_.compare(t) == 0) return true;
  return false;
}

bool Parser::PeekTokenIs(token::TokenType t) const {
  if (peek_token_.type_.compare(t) == 0) return true;
  return false;
}

void Parser::PeekError(token::TokenType t) {
  std::stringstream msg;
  msg << "Expected next token to be " << t << ", got " << peek_token_.type_
      << " instead";
  errors_.push_back(msg.str());
}

static bool IsInfixOperator(token::TokenType type) {
  if (type == token::SLANG_PLUS || type == token::SLANG_MINUS ||
      type == token::SLANG_SLASH || type == token::SLANG_ASTERISK ||
      type == token::SLANG_MODULO || type == token::SLANG_EQ ||
      type == token::SLANG_NOT_EQ || type == token::SLANG_LT ||
      type == token::SLANG_LT_OR_EQ || type == token::SLANG_GT_OR_EQ ||
      type == token::SLANG_GT || type == token::SLANG_LPAREN ||
      type == token::SLANG_AND || type == token::SLANG_OR ||
      type == token::SLANG_LBRACKET || type == token::SLANG_BITWISE_AND ||
      type == token::SLANG_BITWISE_OR || type == token::SLANG_BITWISE_XOR ||
      type == token::SLANG_BITWISE_LEFTSHIFT ||
      type == token::SLANG_BITWISE_RIGHTSHIFT ||
      type == token::SLANG_INCREMENT || type == token::SLANG_DECREMENT)
    return true;
  return false;
}

static bool IsPostfixOperator(token::TokenType type) {
  if (type == token::SLANG_INCREMENT || type == token::SLANG_DECREMENT)
    return true;
  return false;
}

//////////////////////////////////////////////////////////////////

std::shared_ptr<ast::Expression> Parser::ParseExpression(Precedence p) {
  // these are the 'nuds' (null detontations) in the Vaughan Pratt paper
  // 'top down operator precedence'.
  std::shared_ptr<ast::Expression> left_expr = ParseForPrefixExpression();
  if (!left_expr) {
    return nullptr;
  }
  while (!PeekTokenIs(token::SLANG_SEMICOLON) && p < PeekPrecedence()) {
    if (IsInfixOperator(peek_token_.type_)) {
      NextToken();
      if (cur_token_.type_ == token::SLANG_LPAREN) {
        left_expr = ParseCallExpression(left_expr);
      } else if (cur_token_.type_ == token::SLANG_LBRACKET) {
        left_expr = ParseIndexExpression(left_expr);
      } else {  // these are the 'leds' (left denotation)
        left_expr = ParseInfixExpression(left_expr);
      }
    } else {
      return left_expr;
    }
  }

  return left_expr;
}

std::shared_ptr<ast::Expression> Parser::ParseForPrefixExpression() {
  if (cur_token_.type_ == token::SLANG_IDENT)
    return ParseIdentifier();
  else if (cur_token_.type_ == token::SLANG_AT)
    return ParseAtExpression();
  else if (cur_token_.type_ == token::SLANG_NUMBER)
    return ParseNumberLiteral();
  else if (cur_token_.type_ == token::SLANG_BITOP)
    return ParseBitOpExpression();
  else if (cur_token_.type_ == token::SLANG_INCREMENT)
    return ParsePrefixExpression();
  else if (cur_token_.type_ == token::SLANG_DECREMENT)
    return ParsePrefixExpression();
  else if (cur_token_.type_ == token::SLANG_BANG)
    return ParsePrefixExpression();
  else if (cur_token_.type_ == token::SLANG_NOT)
    return ParsePrefixExpression();
  else if (cur_token_.type_ == token::SLANG_MINUS)
    return ParsePrefixExpression();
  else if (cur_token_.type_ == token::SLANG_TRUE)
    return ParseBoolean();
  else if (cur_token_.type_ == token::SLANG_DURATION)
    return ParseDurationExpression();
  else if (cur_token_.type_ == token::SLANG_VELOCITY)
    return ParseVelocityExpression();
  else if (cur_token_.type_ == token::SLANG_ROW)
    return ParseRowExpression();
  else if (cur_token_.type_ == token::SLANG_FALSE)
    return ParseBoolean();
  else if (cur_token_.type_ == token::SLANG_NULL)
    return std::make_shared<ast::NullLiteral>(cur_token_);
  else if (cur_token_.type_ == token::SLANG_LPAREN)
    return ParseGroupedExpression();
  else if (cur_token_.type_ == token::SLANG_FUNCTION)
    return ParseFunctionLiteral();
  else if (cur_token_.type_ == token::SLANG_PHASOR)
    return ParsePhasorLiteral();
  else if (cur_token_.type_ == token::SLANG_COMPUTATION)
    return ParseComputationLiteral();
  else if (cur_token_.type_ == token::SLANG_GRANULAR ||
           cur_token_.type_ == token::SLANG_GRAIN ||
           cur_token_.type_ == token::SLANG_LOOP)
    return ParseGranularExpression();
  else if (cur_token_.type_ == token::SLANG_FM_SYNTH ||
           cur_token_.type_ == token::SLANG_WAV_SYNTH ||
           cur_token_.type_ == token::SLANG_SUB_SYNTH ||
           cur_token_.type_ == token::SLANG_DRUM_SYNTH)
    return ParseSynthExpression();
  else if (cur_token_.type_ == token::SLANG_IMAGESOUNDER)
    return ParseImageSounderExpression();
  else if (cur_token_.type_ == token::SLANG_CLOUD)
    return ParseCloudExpression();
  else if (cur_token_.type_ == token::SLANG_STEP_SEQUENCER)
    return ParseStepSequencerExpression();
  else if (cur_token_.type_ == token::SLANG_PATTERN)
    return ParsePatternExpression();
  else if (cur_token_.type_ == token::SLANG_SAMPLE)
    return ParseSampleExpression();
  else if (cur_token_.type_ == token::SLANG_STRING)
    return ParseStringLiteral();
  else if (cur_token_.type_ == token::SLANG_FX_DELAY ||
           cur_token_.type_ == token::SLANG_FX_REVERB ||
           cur_token_.type_ == token::SLANG_FX_DISTORT ||
           cur_token_.type_ == token::SLANG_FX_LOFI ||
           cur_token_.type_ == token::SLANG_FX_SCULPTOR ||
           cur_token_.type_ == token::SLANG_FX_DIFFUSER ||
           cur_token_.type_ == token::SLANG_FX_MODDELAY ||
           cur_token_.type_ == token::SLANG_FX_COMPRESSOR)
    return ParseStringLiteral();
  else if (cur_token_.type_ == token::SLANG_LBRACKET)
    return ParseArrayLiteral();
  else if (cur_token_.type_ == token::SLANG_LBRACE)
    return ParseHashLiteral();
  else if (cur_token_.type_ == token::SLANG_MIDI_ARRAY)
    return ParseMidiArrayExpression();

  return nullptr;
}

std::shared_ptr<ast::Expression> Parser::ParseIdentifier() {
  return std::make_shared<ast::Identifier>(cur_token_, cur_token_.literal_);
}

std::shared_ptr<ast::Expression> Parser::ParseBoolean() {
  return std::make_shared<ast::BooleanExpression>(
      cur_token_, CurTokenIs(token::SLANG_TRUE));
}

std::shared_ptr<ast::Expression> Parser::ParseArrayLiteral() {
  auto array_lit = std::make_shared<ast::ArrayLiteral>(cur_token_);
  array_lit->elements_ = ParseExpressionList(token::SLANG_RBRACKET);
  return array_lit;
}

std::shared_ptr<ast::Expression> Parser::ParseHashLiteral() {
  auto hash_lit = std::make_shared<ast::HashLiteral>(cur_token_);

  while (!PeekTokenIs(token::SLANG_RBRACE)) {
    NextToken();
    std::shared_ptr<ast::Expression> key = ParseExpression(Precedence::LOWEST);

    if (!ExpectPeek(token::SLANG_COLON)) return nullptr;

    NextToken();
    std::shared_ptr<ast::Expression> val = ParseExpression(Precedence::LOWEST);

    hash_lit->pairs_.insert({key, val});

    if (!PeekTokenIs(token::SLANG_RBRACE) && !ExpectPeek(token::SLANG_COMMA))
      return nullptr;
  }
  if (!ExpectPeek(token::SLANG_RBRACE)) {
    return nullptr;
  }

  return hash_lit;
}

// TODO - DELETE _ FAILED EXPERUMENT!
std::shared_ptr<ast::BitOpExpression> Parser::ParseBitOpExpression() {
  std::shared_ptr<ast::BitOpExpression> exp =
      std::make_shared<ast::BitOpExpression>(cur_token_);

  if (!ExpectPeek(token::SLANG_LPAREN)) {
    std::cerr << "BITOP - NO LPAREN! - returning nullptr \n";
    return nullptr;
  }
  NextToken();

  std::stringstream ss;
  while (!CurTokenIs(token::SLANG_EOFF) && !CurTokenIs(token::SLANG_RPAREN)) {
    ss << cur_token_.literal_;
    NextToken();
  }
  if (!CurTokenIs(token::SLANG_RPAREN)) {
    std::cerr << "OOFT! where ya PAREN?\n";
    return nullptr;
  }
  exp->value_ = ss.str();

  return exp;
}

std::shared_ptr<ast::Expression> Parser::ParseNumberLiteral() {
  auto literal = std::make_shared<ast::NumberLiteral>(cur_token_);
  double val = std::stod(cur_token_.literal_);
  literal->value_ = val;
  return literal;
}

std::shared_ptr<ast::Expression> Parser::ParseAtExpression() {
  auto at = std::make_shared<ast::AtExpression>(cur_token_);
  if (!ExpectPeek(token::SLANG_ASSIGN)) return nullptr;

  NextToken();
  at->midi_ticks_from_now = ParseExpression(Precedence::LOWEST);
  return at;
}

std::shared_ptr<ast::Expression> Parser::ParseDurationExpression() {
  auto dur = std::make_shared<ast::DurationExpression>(cur_token_);
  if (!ExpectPeek(token::SLANG_ASSIGN)) return nullptr;

  NextToken();
  dur->duration_val = ParseExpression(Precedence::LOWEST);
  return dur;
}

std::shared_ptr<ast::Expression> Parser::ParseMidiArrayExpression() {
  auto midi_array = std::make_shared<ast::MidiArrayExpression>(cur_token_);

  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  NextToken();
  midi_array->elements_ = ParseExpression(Precedence::LOWEST);
  if (!ExpectPeek(token::SLANG_RPAREN)) return nullptr;
  return midi_array;
}

std::shared_ptr<ast::Expression> Parser::ParseVelocityExpression() {
  auto vel = std::make_shared<ast::VelocityExpression>(cur_token_);
  if (!ExpectPeek(token::SLANG_ASSIGN)) return nullptr;

  NextToken();
  vel->velocity_val = ParseExpression(Precedence::LOWEST);
  return vel;
}

std::shared_ptr<ast::Expression> Parser::ParseRowExpression() {
  auto row = std::make_shared<ast::RowExpression>(cur_token_);
  if (!ExpectPeek(token::SLANG_ASSIGN)) return nullptr;

  NextToken();
  row->row_val = ParseExpression(Precedence::LOWEST);
  return row;
}

std::shared_ptr<ast::Statement> Parser::ParseIfStatement() {
  auto stmt = std::make_shared<ast::IfStatement>(cur_token_);

  if (!ExpectPeek(token::SLANG_LPAREN)) {
    return nullptr;
  }

  NextToken();
  stmt->condition_ = ParseExpression(Precedence::LOWEST);

  if (!ExpectPeek(token::SLANG_RPAREN)) {
    return nullptr;
  }

  if (!ExpectPeek(token::SLANG_LBRACE)) {
    return nullptr;
  }

  stmt->consequence_ = ParseBlockStatement();

  if (PeekTokenIs(token::SLANG_ELSE)) {
    NextToken();

    if (!ExpectPeek(token::SLANG_LBRACE)) return nullptr;

    stmt->alternative_ = ParseBlockStatement();
  }

  return stmt;
}

std::shared_ptr<ast::Expression> Parser::ParseEveryExpression() {
  ShowTokens();
  auto expression = std::make_shared<ast::EveryExpression>(cur_token_);

  return expression;
}

std::shared_ptr<ast::Expression> Parser::ParsePhasorLiteral() {
  std::cout << "PARSLEY PHASOR\n";
  auto lit = std::make_shared<ast::PhasorLiteral>(cur_token_);
  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  lit->frequency_ = ParseExpression(Precedence::LOWEST);
  return lit;
}

std::shared_ptr<ast::Expression> Parser::ParseFunctionLiteral() {
  auto lit = std::make_shared<ast::FunctionLiteral>(cur_token_);

  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;

  lit->parameters_ = ParseCallParameters();

  if (!ExpectPeek(token::SLANG_LBRACE)) return nullptr;

  lit->body_ = ParseBlockStatement();

  return lit;
}

std::shared_ptr<ast::Expression> Parser::ParseComputationLiteral() {
  auto lit = std::make_shared<ast::ComputationLiteral>(cur_token_);

  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  if (!ExpectPeek(token::SLANG_RPAREN)) return nullptr;

  if (!ExpectPeek(token::SLANG_LBRACE)) return nullptr;

  if (!ExpectPeek(token::SLANG_COMPUTATION_SETUP)) return nullptr;

  // Discard (currently) unused parens
  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  if (!ExpectPeek(token::SLANG_RPAREN)) return nullptr;
  if (!ExpectPeek(token::SLANG_LBRACE)) return nullptr;

  lit->setup_ = ParseBlockStatement();

  if (!ExpectPeek(token::SLANG_COMPUTATION_RUN)) return nullptr;

  // Discard (currently) unused parens
  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  lit->parameters_ = ParseCallParameters();
  // if (!ExpectPeek(token::SLANG_RPAREN)) return nullptr;
  if (!ExpectPeek(token::SLANG_LBRACE)) return nullptr;

  lit->run_ = ParseBlockStatement();

  // if (PeekTokenIs(token::SLANG_SIGNAL_GENERATOR)) {
  //   std::cout << "WUFF< GOT A SIGNAL GEN!\n";
  //   NextToken();
  //   if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  //   if (!ExpectPeek(token::SLANG_RPAREN)) return nullptr;
  //   if (!ExpectPeek(token::SLANG_LBRACE)) return nullptr;

  //   lit->signal_generator_ = ParseBlockStatement();
  // }

  return lit;
}

std::shared_ptr<ast::Expression> Parser::ParseStepSequencerExpression() {
  auto stepper = std::make_shared<ast::StepSequencerExpression>(cur_token_);

  std::cout << "STEPPA!\n";
  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  if (!ExpectPeek(token::SLANG_IDENT)) return nullptr;

  stepper->sequence_ = ParseIdentifier();

  NextToken();

  if (!CurTokenIs(token::SLANG_RPAREN)) {
    std::cout << "OOFT! where ya PAREN?\n";
    return nullptr;
  }

  return stepper;
}

std::shared_ptr<ast::Expression> Parser::ParseSynthExpression() {
  auto synth = std::make_shared<ast::SynthExpression>(cur_token_);

  if (PeekTokenIs(token::SLANG_IDENT)) {
    if (peek_token_.literal_ == "presets") {
      std::cout << "PRESETS!\n";
      auto expr = std::make_shared<ast::SynthPresetExpression>(cur_token_);
      NextToken();
      return expr;
    } else if (peek_token_.literal_ == "rand") {
      std::cout << "RAND PRESET!\n";
      auto expr = std::make_shared<ast::SynthPresetExpression>(cur_token_);
      NextToken();
      return expr;
    } else if (peek_token_.literal_ == "load" ||
               peek_token_.literal_ == "save") {
      NextToken();
      if (!ExpectPeek(token::SLANG_IDENT)) {
        std::cerr << "Need a name for preset!\n";
        return nullptr;
      }

      if (peek_token_.literal_ == "load") {
        std::cout << "LOAD!\n";
        auto expression =
            std::make_shared<ast::SynthLoadExpression>(cur_token_);
        NextToken();
        expression->preset_name_ = cur_token_.literal_;
        return expression;
      } else {
        std::cout << "SAVE!\n";
        auto expression =
            std::make_shared<ast::SynthSaveExpression>(cur_token_);
        NextToken();
        expression->preset_name_ = cur_token_.literal_;
        return expression;
      }
    }
  }

  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  NextToken();

  if (synth->token_.literal_ == "digi") {
    std::cout << "DIGI SYNTH YO!!\n";
    std::stringstream ss;
    while (!CurTokenIs(token::SLANG_EOFF) && !CurTokenIs(token::SLANG_RPAREN)) {
      ss << cur_token_.literal_;
      NextToken();
    }
    synth->sample_path_ = ss.str();
    std::cout << "SAMPLE PATH: " << synth->sample_path_ << std::endl;
  }

  if (!CurTokenIs(token::SLANG_RPAREN)) {
    std::cerr << "OOFT! where ya PAREN?\n";
    return nullptr;
  }
  return synth;
}

std::shared_ptr<ast::Expression> Parser::ParseGranularExpression() {
  auto granular = std::make_shared<ast::GranularExpression>(cur_token_);

  if (cur_token_.type_ == token::SLANG_LOOP) {
    granular->loop_mode_ = 0;
  } else if (cur_token_.type_ == token::SLANG_GRAIN) {
    granular->loop_mode_ = 1;
  } else if (cur_token_.type_ == token::SLANG_GRANULAR) {
    granular->loop_mode_ = 2;
  }

  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  NextToken();

  std::stringstream ss;
  while (!CurTokenIs(token::SLANG_EOFF) && !CurTokenIs(token::SLANG_RPAREN)) {
    ss << cur_token_.literal_;
    NextToken();
  }
  granular->path_ = ss.str();

  if (!CurTokenIs(token::SLANG_RPAREN)) {
    std::cout << "OOFT! where ya PAREN?\n";
    return nullptr;
  }

  return granular;
}

std::shared_ptr<ast::Expression> Parser::ParseCloudExpression() {
  auto cloud = std::make_shared<ast::CloudExpression>(cur_token_);

  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  NextToken();

  std::stringstream ss;
  while (!CurTokenIs(token::SLANG_EOFF) && !CurTokenIs(token::SLANG_RPAREN)) {
    ss << cur_token_.literal_;
    NextToken();
  }
  cloud->path_ = ss.str();

  if (!CurTokenIs(token::SLANG_RPAREN)) {
    std::cout << "OOFT! where ya PAREN?\n";
    return nullptr;
  }

  return cloud;
}

std::shared_ptr<ast::Expression> Parser::ParseImageSounderExpression() {
  auto imagesounder = std::make_shared<ast::ImageSounderExpression>(cur_token_);

  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  NextToken();

  std::stringstream ss;
  while (!CurTokenIs(token::SLANG_EOFF) && !CurTokenIs(token::SLANG_RPAREN)) {
    ss << cur_token_.literal_;
    NextToken();
  }
  imagesounder->path_ = ss.str();

  if (!CurTokenIs(token::SLANG_RPAREN)) {
    std::cout << "OOFT! where ya PAREN?\n";
    return nullptr;
  }

  return imagesounder;
}

std::shared_ptr<ast::Expression> Parser::ParsePatternExpression() {
  auto pattern = std::make_shared<ast::PatternExpression>(cur_token_);

  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  NextToken();

  std::stringstream ss;
  while (!CurTokenIs(token::SLANG_EOFF) && !CurTokenIs(token::SLANG_RPAREN)) {
    ss << cur_token_.literal_;
    NextToken();
  }
  pattern->string_pattern = ss.str();

  if (!CurTokenIs(token::SLANG_RPAREN)) {
    std::cout << "OOFT! where ya PAREN?\n";
    return nullptr;
  }

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return pattern;
}

std::shared_ptr<ast::Expression> Parser::ParseSampleExpression() {
  auto sample = std::make_shared<ast::SampleExpression>(cur_token_);

  if (!ExpectPeek(token::SLANG_LPAREN)) return nullptr;
  NextToken();

  std::stringstream ss;
  while (!CurTokenIs(token::SLANG_EOFF) && !CurTokenIs(token::SLANG_RPAREN)) {
    ss << cur_token_.literal_;
    NextToken();
  }
  sample->path_ = ss.str();

  if (!CurTokenIs(token::SLANG_RPAREN)) {
    std::cout << "OOFT! where ya PAREN?\n";
    return nullptr;
  }

  if (PeekTokenIs(token::SLANG_SEMICOLON)) NextToken();

  return sample;
}

void Parser::ConsumePatternFunctions(
    std::shared_ptr<ast::ProcessStatement> proc) {
  // discard pipe '|'
  NextToken();

  // first token is name of function
  auto func = std::make_shared<ast::PatternFunctionExpression>(cur_token_);
  NextToken();

  // the rest are arguments
  while (!CurTokenIs(token::SLANG_PIPE) && !CurTokenIs(token::SLANG_EOFF)) {
    auto arg = ParseExpression(Precedence::LOWEST);
    if (arg) func->arguments_.push_back(arg);
    NextToken();
  }
  proc->tidal_functions_.push_back(func);
}

std::shared_ptr<ast::Statement> Parser::ParseProcessStatement() {
  auto process = std::make_shared<ast::ProcessStatement>(cur_token_);
  const std::string proc_name = "p" + cur_token_.literal_;  // literal is "10"

  if (!PeekTokenIs(token::SLANG_DOLLAR) && !PeekTokenIs(token::SLANG_HASH) &&
      !PeekTokenIs(token::SLANG_LT)) {
    std::cout << "Error: " << proc_name << " needs '#', '$' or '<' after it";
    if (PeekTokenIs(token::SLANG_IDENT)) {
      std::cout << " - did you mean: " << proc_name << " # "
                << peek_token_.literal_ << ";";
    } else {
      std::cout << ", got '" << peek_token_.literal_ << "'";
    }
    std::cout << "\n  " << proc_name << " # my_comp;      run a comp"
              << "\n  " << proc_name << " $ \"bd*4\";       play a pattern"
              << std::endl;
    return nullptr;
  }

  //  TIDAL PATTERN
  if (PeekTokenIs(token::SLANG_DOLLAR)) {
    NextToken();
    NextToken();

    process->type_ = ProcessType::TidalPattern;

    process->tidal_target_type_ = TidalPatternTargetType::Sample;
    process->tidal_pattern_ = ParseExpression(Precedence::PREFIX);

    // i.e soundgenerators, which implies this pattern is midi data
    if (PeekTokenIs(token::SLANG_IDENT)) {
      NextToken();
      process->tidal_target_type_ = TidalPatternTargetType::MidiNote;
      auto target =
          std::make_shared<ast::Identifier>(cur_token_, cur_token_.literal_);
      process->tidal_targets_.push_back(target->value_);
      while (PeekTokenIs(token::SLANG_COMMA)) {
        NextToken();
        NextToken();
        if (CurTokenIs(token::SLANG_IDENT)) {
          auto next_target = std::make_shared<ast::Identifier>(
              cur_token_, cur_token_.literal_);
          process->tidal_targets_.push_back(next_target->value_);
        }
      }
    }
    NextToken();

    // COMPUTATION
  } else if (PeekTokenIs(token::SLANG_HASH)) {
    NextToken();
    NextToken();

    process->type_ = ProcessType::Computation;

    // ident for the computation object
    process->computation_name_ = ParseExpression(Precedence::PREFIX);

    NextToken();

    // MODULATOR
  } else if (PeekTokenIs(token::SLANG_LT)) {
    process->type_ = ProcessType::Modulator;
    NextToken();
    if (!PeekTokenIsPatternCommandTimerType()) {
      std::cerr << "Need a Pattern Command TYpe! Over, Every, Osc, While or "
                   "Ramp!\n";
      return nullptr;
    }
    NextToken();
    if (cur_token_.type_ == token::SLANG_EVERY)
      process->mod_timer_type_ = ModulatorTimerType::Every;
    else if (cur_token_.type_ == token::SLANG_OSC)
      process->mod_timer_type_ = ModulatorTimerType::Oscillate;
    else if (cur_token_.type_ == token::SLANG_OVER)
      process->mod_timer_type_ = ModulatorTimerType::Over;
    else if (cur_token_.type_ == token::SLANG_RAMP)
      process->mod_timer_type_ = ModulatorTimerType::Ramp;
    // else is checked for above in the PeekTokenIsPatternCommandTimerType()

    NextToken();

    process->mod_loop_len_ = ParseExpression(Precedence::PREFIX);
    NextToken();

    process->mod_pattern_ = ParseExpression(Precedence::PREFIX);
    NextToken();

    process->mod_command_ = cur_token_.literal_;
    NextToken();
  }

  while (CurTokenIs(token::SLANG_PIPE)) ConsumePatternFunctions(process);

  if (!process->tidal_pattern_ && !process->mod_pattern_ &&
      !process->computation_name_) {
    std::cout << "Error: " << proc_name
              << " - couldn't work out what to run (pattern or comp name "
                 "missing?)"
              << std::endl;
    return nullptr;
  }

  return process;
}

std::shared_ptr<ast::Expression> Parser::ParseStringLiteral() {
  return std::make_shared<ast::StringLiteral>(cur_token_, cur_token_.literal_);
}

std::shared_ptr<ast::Expression> Parser::ParsePrefixExpression() {
  auto expression =
      std::make_shared<ast::PrefixExpression>(cur_token_, cur_token_.literal_);

  NextToken();

  expression->right_ = ParseExpression(Precedence::PREFIX);

  return expression;
}

std::shared_ptr<ast::Expression> Parser::ParsePostfixExpression(
    std::shared_ptr<ast::Expression> left) {
  auto expression =
      std::make_shared<ast::PostfixExpression>(cur_token_, cur_token_.literal_);

  expression->left_ = left;

  return expression;
}

std::shared_ptr<ast::Expression> Parser::ParseInfixExpression(
    std::shared_ptr<ast::Expression> left) {
  auto expression = std::make_shared<ast::InfixExpression>(
      cur_token_, cur_token_.literal_, left);

  if (!IsPostfixOperator(cur_token_.type_)) {
    auto precedence = CurPrecedence();
    NextToken();
    expression->right_ = ParseExpression(precedence);
  }

  return expression;
}

std::shared_ptr<ast::Expression> Parser::ParseGroupedExpression() {
  NextToken();
  std::shared_ptr<ast::Expression> expr = ParseExpression(Precedence::LOWEST);
  if (!ExpectPeek(token::SLANG_RPAREN)) return nullptr;
  return expr;
}

Precedence Parser::PeekPrecedence() const {
  auto it = precedences.find(peek_token_.type_);
  if (it != precedences.end()) {
    return it->second;
  }

  return Precedence::LOWEST;
}

Precedence Parser::CurPrecedence() const {
  auto it = precedences.find(cur_token_.type_);
  if (it != precedences.end()) return it->second;
  return Precedence::LOWEST;
}

std::shared_ptr<ast::BlockStatement> Parser::ParseBlockStatement() {
  auto block_stmt = std::make_shared<ast::BlockStatement>(cur_token_);

  NextToken();
  while (!CurTokenIs(token::SLANG_RBRACE) && !CurTokenIs(token::SLANG_EOFF)) {
    auto stmt = ParseStatement();
    if (stmt) {
      block_stmt->statements_.push_back(stmt);
    }
    NextToken();
  }
  return block_stmt;
}

std::vector<std::shared_ptr<ast::Identifier>> Parser::ParseCallParameters() {
  std::vector<std::shared_ptr<ast::Identifier>> identifiers;

  if (PeekTokenIs(token::SLANG_RPAREN)) {
    NextToken();
    return identifiers;
  }

  NextToken();

  auto ident =
      std::make_shared<ast::Identifier>(cur_token_, cur_token_.literal_);
  identifiers.push_back(ident);
  while (PeekTokenIs(token::SLANG_COMMA)) {
    NextToken();
    NextToken();
    auto next_ident =
        std::make_shared<ast::Identifier>(cur_token_, cur_token_.literal_);
    identifiers.push_back(next_ident);
  }

  if (!ExpectPeek(token::SLANG_RPAREN)) {
    return std::vector<std::shared_ptr<ast::Identifier>>();
  }

  return identifiers;
}

std::shared_ptr<ast::Expression> Parser::ParseCallExpression(
    std::shared_ptr<ast::Expression> funct) {
  std::shared_ptr<ast::CallExpression> expr =
      std::make_shared<ast::CallExpression>(cur_token_, funct);
  expr->arguments_ = ParseExpressionList(token::SLANG_RPAREN);
  return expr;
}

std::shared_ptr<ast::Expression> Parser::ParseIndexExpression(
    std::shared_ptr<ast::Expression> left) {
  std::shared_ptr<ast::IndexExpression> expr =
      std::make_shared<ast::IndexExpression>(cur_token_, left);
  NextToken();
  expr->index_ = ParseExpression(Precedence::LOWEST);
  if (!ExpectPeek(token::SLANG_RBRACKET)) {
    std::cerr << "OOGT< NOT GOT RIGHT BRACKET\n";
    return nullptr;
  }
  if (PeekTokenIs(token::SLANG_ASSIGN)) {
    NextToken();
    NextToken();
    expr->new_value_ = ParseExpression(Precedence::LOWEST);
  }

  return expr;
}

std::vector<std::shared_ptr<ast::Expression>> Parser::ParseExpressionList(
    token::TokenType end) {
  std::vector<std::shared_ptr<ast::Expression>> listy;
  if (PeekTokenIs(end)) {
    NextToken();
    return listy;
  }

  NextToken();
  listy.push_back(ParseExpression(Precedence::LOWEST));

  while (PeekTokenIs(token::SLANG_COMMA)) {
    NextToken();
    if (PeekTokenIs(end)) break;  // trailing comma
    NextToken();
    listy.push_back(ParseExpression(Precedence::LOWEST));
  }
  if (!ExpectPeek(end)) {
    return std::vector<std::shared_ptr<ast::Expression>>();
  }

  return listy;
}

void Parser::ShowTokens() {
  std::cout << "CUR TOKEN is " << cur_token_.type_ << " // Peek Token is "
            << peek_token_.type_ << std::endl;
}

bool Parser::PeekTokenIsPatternCommandTimerType() {
  if (PeekTokenIs(token::SLANG_EVERY) || PeekTokenIs(token::SLANG_OVER) ||
      PeekTokenIs(token::SLANG_RAMP) || PeekTokenIs(token::SLANG_OSC))
    return true;
  return false;
}

}  // namespace parser

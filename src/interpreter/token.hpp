#pragma once

#include <string>

namespace token {
using TokenType = std::string;

// General Programming Language constructs///////
// ///////

const TokenType SLANG_ILLEGAL = "ILLEGAL";
const TokenType SLANG_EOFF = "EOF";

const TokenType SLANG_IDENT = "IDENT";
const TokenType SLANG_NUMBER = "NUMBER";
const TokenType SLANG_STRING = "STRING";

const TokenType SLANG_ASSIGN = "=";
const TokenType SLANG_PLUS = "+";
const TokenType SLANG_MINUS = "-";
const TokenType SLANG_BANG = "!";
const TokenType SLANG_NOT = "~";
const TokenType SLANG_ASTERISK = "*";
const TokenType SLANG_SLASH = "/";
const TokenType SLANG_MODULO = "%";

const TokenType SLANG_LT = "<";
const TokenType SLANG_LT_OR_EQ = "<=";
const TokenType SLANG_GT = ">";
const TokenType SLANG_GT_OR_EQ = ">=";

const TokenType SLANG_COMMA = ",";
const TokenType SLANG_COLON = ":";
const TokenType SLANG_SEMICOLON = ";";

const TokenType SLANG_LPAREN = "(";
const TokenType SLANG_RPAREN = ")";
const TokenType SLANG_LBRACE = "{";
const TokenType SLANG_RBRACE = "}";
const TokenType SLANG_LBRACKET = "[";
const TokenType SLANG_RBRACKET = "]";

const TokenType SLANG_BREAK = "BREAK";
const TokenType SLANG_FOR = "FOR";
const TokenType SLANG_FUNCTION = "FUNCTION";
const TokenType SLANG_COMPUTATION = "COMPUTATION";
const TokenType SLANG_COMPUTATION_SETUP = "COMPUTATION_SETUP";
const TokenType SLANG_COMPUTATION_RUN = "COMPUTATION_RUN";
const TokenType SLANG_SIGNAL_GENERATOR = "SIGNAL_GENERATOR";
const TokenType SLANG_PHASOR = "PHASOR";
const TokenType SLANG_LET = "LET";
const TokenType SLANG_TRUE = "TRUE";
const TokenType SLANG_FALSE = "FALSE";
const TokenType SLANG_NULL = "NULL";
const TokenType SLANG_IF = "IF";
const TokenType SLANG_ELSE = "ELSE";
const TokenType SLANG_RETURN = "RETURN";

const TokenType SLANG_EQ = "==";
const TokenType SLANG_NOT_EQ = "!=";

const TokenType SLANG_INCREMENT = "++";
const TokenType SLANG_DECREMENT = "--";

const TokenType SLANG_AND = "&&";
const TokenType SLANG_OR = "||";

const TokenType SLANG_BITWISE_AND = "&";
const TokenType SLANG_BITWISE_OR = "|";
const TokenType SLANG_BITWISE_XOR = "^";
const TokenType SLANG_BITWISE_LEFTSHIFT = "<<";
const TokenType SLANG_BITWISE_RIGHTSHIFT = ">>";

// Soundb0ard specific //////////////////
// /////////////////////////

const TokenType SLANG_AT = "AT";
const TokenType SLANG_FX_DELAY = "FX_DELAY";
const TokenType SLANG_FX_REVERB = "FX_REVERB";
const TokenType SLANG_FX_DISTORT = "FX_DISTORT";
const TokenType SLANG_FX_LOFI = "FX_LOFI";
const TokenType SLANG_FX_SCULPTOR = "FX_SCULPTOR";
const TokenType SLANG_FX_DIFFUSER = "FX_DIFFUSER";
const TokenType SLANG_FX_MODDELAY = "FX_MODDELAY";
const TokenType SLANG_FX_COMPRESSOR = "FX_COMPRESSOR";
const TokenType SLANG_BPM = "BPM";
const TokenType SLANG_BITOP = "BITOP";
const TokenType SLANG_DURATION = "DURATION";
const TokenType SLANG_EVERY = "EVERY";
const TokenType SLANG_HELP = "HELP";
const TokenType SLANG_INFO = "INFO";
const TokenType SLANG_LS = "LS";
const TokenType SLANG_OSC = "OSCILLATE";
const TokenType SLANG_OVER = "OVER";
const TokenType SLANG_PAN = "PAN";
const TokenType SLANG_PATTERN = "PATTERN";
const TokenType SLANG_PLAY = "PLAY";
const TokenType SLANG_PS = "PS";
const TokenType SLANG_RAMP = "RAMP";
const TokenType SLANG_SET = "SET";
const TokenType SLANG_STRATEGY = "STRATEGY";
const TokenType SLANG_VELOCITY = "VELOCITY";
const TokenType SLANG_ROW = "ROW";
const TokenType SLANG_VOLUME = "VOLUME";

// instruments
const TokenType SLANG_SAMPLE = "SAMPLE";
const TokenType SLANG_GRANULAR = "GRANULAR";
const TokenType SLANG_GRAIN = "GRAIN";
const TokenType SLANG_LOOP = "LOOP";
const TokenType SLANG_FM_SYNTH = "FM_SYNTH";
const TokenType SLANG_WAV_SYNTH = "WAV_SYNTH";
const TokenType SLANG_SUB_SYNTH = "SUB_SYNTH";
const TokenType SLANG_DRUM_SYNTH = "DRUM_SYNTH";
const TokenType SLANG_IMAGESOUNDER = "IMAGESOUNDER";
const TokenType SLANG_CLOUD = "CLOUD";

const TokenType SLANG_MIDI_ARRAY = "MIDI_ARRAY";

const TokenType SLANG_PROC = "PROC";
const TokenType SLANG_PROC_ID = "PROC_ID";
// Process pattern types
const TokenType SLANG_DOLLAR = "$";  // environment vars in pattern
const TokenType SLANG_HASH = "#";    // values in pattern, targets follow

const TokenType SLANG_PIPE = "|";  // separtes pattern functions from pattern

const TokenType SLANG_STEP_SEQUENCER = "STEP_SEQUENCER";

class Token {
 public:
  Token() {}
  Token(TokenType type, std::string literal)
      : type_{type}, literal_{literal} {};

  friend std::ostream &operator<<(std::ostream &, const Token &);

 public:
  TokenType type_;
  std::string literal_;
};

TokenType LookupIdent(std::string ident);
bool IsKeyword(const std::string &ident);

}  // namespace token

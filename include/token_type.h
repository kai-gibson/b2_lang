#ifndef TOKEN_TYPE_H
#define TOKEN_TYPE_H

#include <string_view>

#include "utils/container.h"

enum class TokenType : int8_t {
  Plus,
  Minus,
  Asterisk,
  ForwardSlash,
  FloatLiteral,
  IntLiteral,
  StringLiteral,
  BinaryLiteral,
  HexLiteral,
  Identifier,
  LParen,
  RParen,
  Assignment,
  Colon,
  LessThan,
  GreaterThan,
  LessThanEquals,
  GreaterThanEquals,
  Equals,
  NotEquals,
  LSquareBracket,
  RSquareBracket,
  DotStar,
  Dot,
  Ampersand,
  Comma,
  SingleArrow,

  // Keywords
  Set,
  Show,
  Function,
  End,
  Return,
  And,
  Or,
  If,
  Else,
  Not,
  ElseIf,
  Loop,
  Break,
  In,
  Cycle,
  // EOF
  EndOfFile,
};

constexpr auto KEYWORDS = to_static_map<std::string_view, TokenType>({
    {"set", TokenType::Set},
    {"show", TokenType::Show},
    {"func", TokenType::Function},
    {"end", TokenType::End},
    {"return", TokenType::Return},
    {"and", TokenType::And},
    {"or", TokenType::Or},
    {"if", TokenType::If},
    {"else", TokenType::Else},
    {"not", TokenType::Not},
    {"elseif", TokenType::ElseIf},
    {"loop", TokenType::Loop},
    {"break", TokenType::Break},
    {"in", TokenType::In},
    {"cycle", TokenType::Cycle},
});

constexpr auto PREFIX_TOKENS = to_static_set<TokenType>({
    TokenType::Minus,
    TokenType::Not,
    TokenType::Ampersand,
});

constexpr auto POSTFIX_TOKENS = to_static_set<TokenType>({
    TokenType::DotStar,
    TokenType::LSquareBracket,
    TokenType::Dot,
});

#endif  // TOKEN_TYPE_H

#include "lexer.h"

#include <cctype>
#include <expected>

#include "compile_error.h"

// free pure functions
auto is_identifier_char(char chr) -> bool {
  return std::isalnum(chr) || chr == '_' || chr == '-';
}

auto is_symbol_char(char chr) -> bool {
  switch (chr) {
    case '+':
    case '-':
    case '*':
    case '/':
    case '(':
    case ')':
    case '=':
    case ':':
    case '<':
    case '>':
    case '{':
    case '}':
    case '!':
    case '[':
    case ']':
    case '.':
    case '&':
    case ',':
      return true;
    default:
      return false;
  }
}

struct UnescapeError {
  char unknown;
};

auto unescape_string(std::string string)
    -> std::expected<std::string, std::string> {
  std::string output;
  output.reserve(string.size());

  for (size_t index = 0; index < string.size(); index++) {
    if (string[index] == '\\') {
      if (index == string.size() - 1) {
        return std::unexpected("Invalid character escape, end of literal");
      }

      index += 1;
      switch (string[index]) {
        case '\'':
          output.push_back('\'');
          break;
        case '\"':
          output.push_back('\"');
          break;
        case '\\':
          output.push_back('\\');
          break;
        case 'a':
          output.push_back('\a');
          break;
        case 'b':
          output.push_back('\b');
          break;
        case 'f':
          output.push_back('\f');
          break;
        case 'n':
          output.push_back('\n');
          break;
        case 'r':
          output.push_back('\r');
          break;
        case 't':
          output.push_back('\t');
          break;
        case 'v':
          output.push_back('\v');
          break;
        default:
          return std::unexpected(std::format(
              "Invalid character escape sequence, \\{} not recognised",
              string[index]));
      }
    } else {
      output.push_back(string[index]);
    }
  }

  return output;
}

auto Lexer::current() -> char {
  return index < data.size() ? data[index] : '\0';
}

auto Lexer::peek() -> char {
  return index + 1 < data.size() ? data[index + 1] : '\0';
}

auto Lexer::parse_binary_literal() -> Token {
  size_t start = index;
  auto token_type = TokenType::BinaryLiteral;

  advance();  // '0'
  advance();  // 'b'

  while (current() == '0' || current() == '1') advance();

  return {token_type, data.substr(start, index - start), token_location};
}

auto is_hex(char c) -> bool {
  if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
      (c >= 'A' && c <= 'F')) {
    return true;
  }

  return false;
}

auto Lexer::parse_hex_literal() -> Token {
  size_t start = index;
  auto token_type = TokenType::HexLiteral;

  advance();  // '0'
  advance();  // 'x'

  while (is_hex(current())) advance();
  return {token_type, data.substr(start, index - start), token_location};
}

auto Lexer::parse_number() -> Token {
  if (current() == '0') {
    if (peek() == 'b') {
      return parse_binary_literal();
    } else if (peek() == 'x') {
      return parse_hex_literal();
    }
  }
  size_t start = index;

  auto token_type = TokenType::IntLiteral;

  while (std::isdigit(current())) advance();

  if (current() == '.' && std::isdigit(peek())) {
    token_type = TokenType::FloatLiteral;
    advance();
    while (std::isdigit(current())) advance();
  }

  return {token_type, data.substr(start, index - start), token_location};
}

auto Lexer::parse_string_literal() -> Token {
  consume('"', "Expected '\"' to begin string literal");

  auto location = token_location;
  size_t start = index;

  while (current() != '"') {
    if (current() == '\0') {
      throw LexerError(token_location, "Unterminated string literal");
    }
    advance();
  }

  advance();
  auto string = data.substr(start, index - start - 1);
  auto unescaped = unescape_string(std::move(string));
  if (!unescaped.has_value()) {
    throw LexerError(token_location, "{}", unescaped.error());
  }

  return {TokenType::StringLiteral, *unescaped, location};
}

auto Lexer::parse_identifier() -> Token {
  auto location = token_location;
  size_t start = index;
  while (is_identifier_char(current())) advance();
  auto word = data.substr(start, index - start);

  if (auto found = KEYWORDS.find(word); found) {
    return {*found, word, location};
  }

  return {TokenType::Identifier, word, location};
}

auto Lexer::next_token() -> Token {
  while (index < data.size() && std::isspace(current())) advance();

  if (index >= data.size() || current() == '\0') {
    return {TokenType::EndOfFile, "", token_location};
  }

  token_location = current_location;

  if (current() == '"') return parse_string_literal();
  if (is_symbol_char(current())) return parse_symbol();
  if (std::isdigit(current())) return parse_number();
  if (is_identifier_char(current())) return parse_identifier();

  current_location = token_location;
  advance();
  return {TokenType::EndOfFile, "", token_location};
}

auto Lexer::parse_symbol() -> Token {
  switch (current()) {
    case '(':
      advance();
      return {TokenType::LParen, "(", token_location};
    case ')':
      advance();
      return {TokenType::RParen, ")", token_location};
    case '+':
      advance();
      return {TokenType::Plus, "+", token_location};
    case '*':
      advance();
      return {TokenType::Asterisk, "*", token_location};
    case '/':
      advance();
      return {TokenType::ForwardSlash, "/", token_location};
    case ':':
      advance();
      return {TokenType::Colon, ":", token_location};
    case '[':
      advance();
      return {TokenType::LSquareBracket, "[", token_location};
    case ']':
      advance();
      return {TokenType::RSquareBracket, "]", token_location};
    case '&':
      advance();
      return {TokenType::Ampersand, "&", token_location};
    case ',':
      advance();
      return {TokenType::Comma, ",", token_location};
    case '-': {
      advance();
      if (current() == '>') {
        advance();
        return {TokenType::SingleArrow, "->", token_location};
      } else {
        return {TokenType::Minus, "-", token_location};
      }
    }
    case '=': {
      advance();
      if (current() == '=') {
        advance();
        return {TokenType::Equals, "==", token_location};
      } else {
        return {TokenType::Assignment, "=", token_location};
      }
    }
    case '<': {
      advance();
      if (current() == '=') {
        advance();
        return {TokenType::LessThanEquals, "<=", token_location};
      } else {
        return {TokenType::LessThan, "<", token_location};
      }
    }
    case '>': {
      advance();
      if (current() == '=') {
        advance();
        return {TokenType::GreaterThanEquals, ">=", token_location};
      } else {
        return {TokenType::GreaterThan, ">", token_location};
      }
    }
    case '!': {
      if (peek() == '=') {
        advance();
        advance();
        return {TokenType::NotEquals, "!=", token_location};
      } else {
        throw LexerError(token_location, "Error: Unknown token: {}{}", '!',
                         current());
      }
    }
    case '.': {
      if (peek() == '*') {
        advance();
        advance();
        return {TokenType::DotStar, ".*", token_location};
      } else {
        advance();
        return {TokenType::Dot, ".", token_location};
      }
    }
    default:
      throw LexerError(token_location, "Error: Unknown token: {}", current());
  }
}

auto Lexer::tokenise() -> Tokens {
  Tokens tokens;

  Token token = next_token();

  while (token.type != TokenType::EndOfFile) {
    tokens.push_back(token);
    token = next_token();
  }

  tokens.push_back(token);
  return tokens;
}

void Lexer::advance() {
  if (current() == '\n') {
    current_location.column = 1;
    current_location.line += 1;
  } else {
    current_location.column += 1;
  }

  index += 1;
}

void Lexer::consume(char expected, const std::string_view error_message) {
  if (current() != expected) {
    throw LexerError(token_location, "{}. Expected token: '{}', got: '{}'",
                     error_message, expected, current());
  }

  advance();
}

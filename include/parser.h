#ifndef PARSER_H
#define PARSER_H

#include <algorithm>
#include <array>
#include <string_view>

#include "ast.h"
#include "lexer.h"

constexpr auto is_builtin_type(std::string_view target) -> bool {
  constexpr std::array builtin_types = {
      "Int8",   "Int16",  "Int32",   "Int64",   "UInt8",  "UInt16",
      "UInt32", "UInt64", "Float32", "Float64", "String", "Bool"};

  return std::ranges::any_of(
      builtin_types,
      [target](std::string_view item) -> bool { return item == target; });
}

struct BindingPower {
  int32_t left;
  int32_t right;
};
auto binary_binding_power(TokenType t) -> BindingPower;
auto prefix_binding_power(TokenType t) -> BindingPower;
auto postfix_binding_power(TokenType t) -> BindingPower;

const std::vector<TokenType> IF_TERMINATORS = {TokenType::ElseIf,
                                               TokenType::Else, TokenType::End};

bool contains(const std::vector<TokenType>& terminators, TokenType token);

class Parser {
 public:
  Parser(const Tokens& tokens) : tokens(tokens) {}
  auto parse_top_level() -> std::unique_ptr<Statement>;

 private:
  void advance();
  auto peek() -> const Token&;
  auto consume(TokenType expected) -> const Token&;

  auto parse_primary_expression() -> std::unique_ptr<Expression>;
  auto parse_paren_expression() -> std::unique_ptr<Expression>;
  auto parse_float_expression() -> std::unique_ptr<Expression>;
  auto parse_identifier_expression() -> std::unique_ptr<Expression>;
  auto parse_function_call_expression(Token& name)
      -> std::unique_ptr<Expression>;
  auto parse_binary_expression(std::unique_ptr<Expression> lhs,
                               int32_t min_precedence)
      -> std::unique_ptr<Expression>;
  auto parse_expression(int32_t binding_power_min)
      -> std::unique_ptr<Expression>;
  auto parse_type_expression() -> std::unique_ptr<Expression>;
  auto parse_identifier_type_expression() -> std::unique_ptr<Expression>;
  auto parse_pointer_type_expression() -> std::unique_ptr<Expression>;
  auto parse_array_type_expression() -> std::unique_ptr<Expression>;
  auto parse_slice_type_expression() -> std::unique_ptr<Expression>;
  auto parse_int_expression() -> std::unique_ptr<Expression>;
  auto parse_prefix_expression(int32_t binding_power_min)
      -> std::unique_ptr<Expression>;
  auto make_postfix_expression(std::unique_ptr<Expression> lhs)
      -> std::unique_ptr<Expression>;
  auto parse_unary_expression(int32_t binding_power_min)
      -> std::unique_ptr<Expression>;
  auto parse_address_of_expression(int32_t binding_power_min)
      -> std::unique_ptr<Expression>;
  auto parse_array_literal() -> std::unique_ptr<Expression>;
  auto parse_string_literal() -> std::unique_ptr<Expression>;
  auto parse_index_expr(std::unique_ptr<Expression> lhs)
      -> std::unique_ptr<Expression>;
  auto parse_binary_literal() -> std::unique_ptr<Expression>;
  auto parse_hex_literal() -> std::unique_ptr<Expression>;

  auto parse_identifier_statement() -> std::unique_ptr<Statement>;
  auto parse_statement() -> std::unique_ptr<Statement>;
  auto parse_variable_declaration(Token& name) -> std::unique_ptr<Statement>;
  auto parse_variable_assignment() -> std::unique_ptr<Statement>;
  auto parse_show_statement() -> std::unique_ptr<Statement>;
  auto parse_function_declaration() -> std::unique_ptr<Statement>;
  auto parse_return_statement() -> std::unique_ptr<Statement>;
  auto parse_if_statement() -> std::unique_ptr<Statement>;
  auto parse_if() -> std::unique_ptr<Statement>;
  auto parse_block_statement(const std::vector<TokenType>& terminators)
      -> std::unique_ptr<Statement>;
  auto parse_loop() -> std::unique_ptr<Statement>;
  auto parse_break_statement() -> std::unique_ptr<Statement>;
  auto parse_cycle_statement() -> std::unique_ptr<Statement>;

  auto parse_slice_expression(std::unique_ptr<Expression> lhs,
                              std::unique_ptr<Expression> start = nullptr)
      -> std::unique_ptr<Expression>;
  auto parse_param() -> std::unique_ptr<Statement>;

  // vars
  const Tokens& tokens;
  const FunctionDeclarationStmt* current_function = nullptr;
  std::size_t index = 0;
};

#endif  // PARSER_H

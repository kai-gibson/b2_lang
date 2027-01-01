#ifndef AST_H
#define AST_H

#include <boost/multiprecision/cpp_int.hpp>
namespace bmp = boost::multiprecision;
#include <cassert>
#include <string>
#include <vector>

#include "operation.h"
#include "source_location.h"
#include "types.h"

enum class NodeKind : uint8_t {
  Statement,
  Expression,
};

struct Node {
  NodeKind node_kind;
  SourceLocation source_location;

  Node(SourceLocation source_location, NodeKind node_kind)
      : node_kind(node_kind), source_location(source_location) {}
};

enum class StatementKind : uint8_t {
  Program,
  FunctionDeclaration,
  VariableAssignment,
  VariableDeclaration,
  Show,
  Return,
  If,
  Block,
  Loop,
  Break,
  Cycle,
  FunctionParameter,
  Expression,
};

struct Statement : Node {
  static constexpr NodeKind KIND = NodeKind::Statement;
  StatementKind stmt_kind;

  Statement(SourceLocation source_location, StatementKind stmt_kind)
      : Node(source_location, KIND), stmt_kind(stmt_kind) {}
};

enum class ExpressionKind : uint8_t {
  FloatLiteral,
  Binary,
  Variable,
  FunctionCall,
  Type,
  PointerType,
  ArrayType,
  IntLiteral,
  Unary,
  AddressOf,
  Dereference,
  ArrayLiteral,
  ArrayAccess,
  DotAccess,
  SliceType,
  Slice,
  StringLiteral,
};

struct Expression : Node {
  ExpressionKind expr_kind;
  static constexpr NodeKind KIND = NodeKind::Expression;

  Expression(SourceLocation source_location, ExpressionKind expr_kind)
      : Node(source_location, KIND), expr_kind(expr_kind) {}
};

/* Statements */
struct ProgramStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::Program;
  ProgramStmt(SourceLocation source_location)
      : Statement(source_location, KIND) {}

  std::vector<std::unique_ptr<Statement>> functions;
};

struct FunctionDeclarationStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::FunctionDeclaration;
  FunctionDeclarationStmt(SourceLocation source_location, std::string name)
      : Statement(source_location, KIND), name(std::move(name)) {}

  std::string name;
  std::vector<std::unique_ptr<Statement>> parameters;

  std::unique_ptr<Expression> return_type;
  std::unique_ptr<Statement> statements;

  FunctionType* resolved_type{};
};

struct VariableAssignmentStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::VariableAssignment;
  VariableAssignmentStmt(SourceLocation source_location,
                         std::unique_ptr<Expression> place_expr,
                         std::unique_ptr<Expression> value_expr)
      : Statement(source_location, KIND),
        place_expr(std::move(place_expr)),
        value_expr(std::move(value_expr)) {}

  std::unique_ptr<Expression> place_expr;
  std::unique_ptr<Expression> value_expr;
  Type* assignment_type{};
};

struct VariableDeclarationStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::VariableDeclaration;

  VariableDeclarationStmt(SourceLocation source_location, std::string name,
                          std::unique_ptr<Expression> value,
                          std::unique_ptr<Expression> type_identifier)
      : Statement(source_location, KIND),
        name(std::move(name)),
        value(std::move(value)),
        type_identifier(std::move(type_identifier)) {}

  std::string name;
  std::unique_ptr<Expression> value;
  std::unique_ptr<Expression> type_identifier;
  Type* declaration_type{};
};

struct ShowStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::Show;
  ShowStmt(SourceLocation source_location, std::unique_ptr<Expression> expr)
      : Statement(source_location, KIND), expr(std::move(expr)) {}

  std::unique_ptr<Expression> expr;
  Type* expr_type{};
};

struct ReturnStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::Return;
  ReturnStmt(SourceLocation source_location, std::unique_ptr<Expression> expr)
      : Statement(source_location, KIND), expr(std::move(expr)) {}

  std::unique_ptr<Expression> expr = nullptr;
  Type* expr_type{};
};

struct IfStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::If;
  IfStmt(SourceLocation source_location) : Statement(source_location, KIND) {}

  std::unique_ptr<Expression> condition;
  std::unique_ptr<Statement> if_then;
  std::unique_ptr<Statement> if_else;
};

struct BlockStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::Block;
  BlockStmt(SourceLocation source_location)
      : Statement(source_location, KIND) {}

  std::vector<std::unique_ptr<Statement>> statements;
};

struct LoopStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::Loop;
  LoopStmt(SourceLocation source_location) : Statement(source_location, KIND) {}

  std::unique_ptr<Statement> body;
};

struct BreakStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::Break;
  BreakStmt(SourceLocation source_location)
      : Statement(source_location, KIND) {}
};

struct CycleStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::Cycle;
  CycleStmt(SourceLocation source_location)
      : Statement(source_location, KIND) {}
};

struct FunctionParameterStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::FunctionParameter;
  FunctionParameterStmt(SourceLocation source_location, std::string name,
                        std::unique_ptr<Expression> type_identifier)
      : Statement(source_location, KIND),
        name(std::move(name)),
        type_identifier(std::move(type_identifier)) {}

  std::string name;
  std::unique_ptr<Expression> type_identifier;
  Type* type{};
};

struct ExpressionStmt : Statement {
  static constexpr StatementKind KIND = StatementKind::Expression;
  ExpressionStmt(SourceLocation source_location,
                 std::unique_ptr<Expression> expr)
      : Statement(source_location, KIND), expr(std::move(expr)) {}

  std::unique_ptr<Expression> expr;
};

/* Expressions */
struct FloatLiteralExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::FloatLiteral;

  FloatLiteralExpr(SourceLocation source_location, double value)
      : Expression(source_location, KIND), value(value) {}

  double value;
  Type* resolved_type{};
};

struct BinaryExpr : public Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::Binary;

  BinaryExpr(SourceLocation source_location, BinaryOperation op,
             std::unique_ptr<Expression> lhs, std::unique_ptr<Expression> rhs)
      : Expression(source_location, KIND),
        op(op),
        lhs(std::move(lhs)),
        rhs(std::move(rhs)) {}

  BinaryOperation op;
  std::unique_ptr<Expression> lhs, rhs;
  Type* operand_type{};
  Type* resolved_type{};
};

struct VariableExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::Variable;
  VariableExpr(SourceLocation source_location, std::string name)
      : Expression(source_location, KIND), name(std::move(name)) {}

  std::string name;
  Type* resolved_type{};
};

struct Argument {
  std::unique_ptr<Expression> argument;
  Type* type = nullptr;
};

struct FunctionCallExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::FunctionCall;
  FunctionCallExpr(SourceLocation source_location, std::string name)
      : Expression(source_location, KIND), name(std::move(name)) {}

  std::string name;
  std::vector<Argument> arguments;
};

struct TypeExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::Type;
  TypeExpr(SourceLocation source_location, std::string name)
      : Expression(source_location, KIND), name(std::move(name)) {}

  std::string name;
};

struct PointerTypeExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::PointerType;
  PointerTypeExpr(SourceLocation source_location)
      : Expression(source_location, KIND) {}

  std::unique_ptr<Expression> base_type;
};

struct ArrayTypeExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::ArrayType;
  ArrayTypeExpr(SourceLocation source_location,
                std::unique_ptr<Expression> size,
                std::unique_ptr<Expression> base_type)
      : Expression(source_location, KIND),
        size(std::move(size)),
        base_type(std::move(base_type)) {}

  std::unique_ptr<Expression> size;
  std::unique_ptr<Expression> base_type;
};

struct IntLiteralExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::IntLiteral;
  IntLiteralExpr(SourceLocation source_location, bmp::int128_t value)
      : Expression(source_location, KIND), value(std::move(value)) {}

  bmp::int128_t value;
  Type* resolved_type{};
};

struct UnaryExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::Unary;
  UnaryExpr(SourceLocation source_location, UnaryOperation op,
            std::unique_ptr<Expression> operand)
      : Expression(source_location, KIND),
        op(op),
        operand(std::move(operand)) {}

  UnaryOperation op;
  std::unique_ptr<Expression> operand;
  Type* resolved_type{};
};

struct AddressOfExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::AddressOf;
  AddressOfExpr(SourceLocation source_location,
                std::unique_ptr<Expression> place_expr)
      : Expression(source_location, KIND), place_expr(std::move(place_expr)) {}

  std::unique_ptr<Expression> place_expr;
  Type* place_type{};
  Type* resolved_type{};
};

struct DereferenceExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::Dereference;
  DereferenceExpr(SourceLocation source_location,
                  std::unique_ptr<Expression> pointer)
      : Expression(source_location, KIND), pointer(std::move(pointer)) {}

  std::unique_ptr<Expression> pointer;
  Type* resolved_type{};
};

struct ArrayLiteralExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::ArrayLiteral;
  ArrayLiteralExpr(SourceLocation source_location)
      : Expression(source_location, KIND) {}

  Type* element_type{};
  Type* array_type{};
  std::vector<std::unique_ptr<Expression>> elements;
};

struct IndexExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::ArrayAccess;
  IndexExpr(SourceLocation source_location,
            std::unique_ptr<Expression> place_expr,
            std::unique_ptr<Expression> index_value)
      : Expression(source_location, KIND),
        place_expr(std::move(place_expr)),
        index_value(std::move(index_value)) {}

  Type* resolved_type{};
  Type* place_type{};
  std::unique_ptr<Expression> place_expr;
  std::unique_ptr<Expression> index_value;
};

struct DotAccessExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::DotAccess;
  DotAccessExpr(SourceLocation source_location,
                std::unique_ptr<Expression> place_expr, std::string identifier)
      : Expression(source_location, KIND),
        place_expr(std::move(place_expr)),
        identifier(std::move(identifier)) {}

  Type* resolved_type{};
  Type* place_type{};
  std::unique_ptr<Expression> place_expr;
  std::string identifier;
};

struct SliceTypeExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::SliceType;
  SliceTypeExpr(SourceLocation source_location,
                std::unique_ptr<Expression> base_type)
      : Expression(source_location, KIND), base_type(std::move(base_type)) {}

  std::unique_ptr<Expression> base_type;
};

struct SliceExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::Slice;
  SliceExpr(SourceLocation source_location,
            std::unique_ptr<Expression> place_expr,
            std::unique_ptr<Expression> start_expr,
            std::unique_ptr<Expression> end_expr)
      : Expression(source_location, KIND),
        place_expr(std::move(place_expr)),
        start_expr(std::move(start_expr)),
        end_expr(std::move(end_expr)) {}

  Type* place_type{};
  Type* resolved_type{};
  std::unique_ptr<Expression> place_expr;
  std::unique_ptr<Expression> start_expr = nullptr;
  std::unique_ptr<Expression> end_expr = nullptr;
};

struct StringLiteralExpr : Expression {
  static constexpr ExpressionKind KIND = ExpressionKind::StringLiteral;
  StringLiteralExpr(SourceLocation source_location, std::string_view value)
      : Expression(source_location, KIND), value(value) {}

  Type* resolved_type{};
  std::string_view value;
};

template <class T>
auto cast_node(Node* node) -> T* {
  assert(node->node_kind == T::KIND);
  if (node->node_kind != T::KIND) throw std::runtime_error("Bad Node cast");

  return static_cast<T*>(node);
}

template <class T>
auto cast_expr(Expression* expr) -> T* {
  assert(expr->expr_kind == T::KIND);
  if (expr->expr_kind != T::KIND) throw std::runtime_error("Bad Node cast");

  return static_cast<T*>(expr);
}

template <class T>
auto cast_stmt(Statement* stmt) -> T* {
  assert(stmt->stmt_kind == T::KIND);
  if (stmt->stmt_kind != T::KIND) throw std::runtime_error("Bad Node cast");

  return static_cast<T*>(stmt);
}

#endif  // AST_H

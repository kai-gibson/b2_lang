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

// forward declaration
struct Visitor;

enum class NodeKind : uint8_t {
  FloatLiteralExpression,
  BinaryExpression,
  VariableExpression,
  VariableAssignmentStatement,
  VariableDeclarationStatement,
  ShowStatement,
  FunctionDeclaration,
  FunctionCall,
  Program,
  ReturnStatement,
  TypeExpression,
  PointerTypeExpression,
  ArrayTypeExpression,
  IntLiteralExpression,
  IfStatement,
  BlockStatement,
  LoopStatement,
  BreakStatement,
  CycleStatement,
  UnaryExpression,
  AddressOfExpression,
  DereferenceExpression,
  FunctionParameterStatement,
  ArrayLiteralExpression,
  ArrayAccessExpression,
  DotAccessExpression,
  SliceTypeExpression,
};

/*
   Expressions produce values, and so have resolved_type's
   Statements do NOT produce values
 */

class ASTNode {
 public:
  ASTNode(SourceLocation source_location, NodeKind kind)
      : source_location(source_location), kind_(kind) {}

  virtual ~ASTNode() = default;
  virtual auto accept(Visitor& v) -> void = 0;
  auto kind() -> NodeKind { return this->kind_; };
  SourceLocation source_location;

 private:
  NodeKind kind_;
};

struct BlockStatement : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::BlockStatement;
  BlockStatement(SourceLocation source_location)
      : ASTNode(source_location, KIND) {}

  std::vector<std::unique_ptr<ASTNode>> statements;
  void accept(Visitor& v) override;
};

struct FloatLiteralExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::FloatLiteralExpression;

  FloatLiteralExpression(double value, SourceLocation source_location)
      : ASTNode(source_location, KIND), value(value) {}

  double value;
  Type* resolved_type{};
  void accept(Visitor& v) override;
};

struct BinaryExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::BinaryExpression;

  BinaryExpression(BinaryOperation op, std::unique_ptr<ASTNode> lhs,
                   std::unique_ptr<ASTNode> rhs, SourceLocation source_location)
      : ASTNode(source_location, KIND),
        op(op),
        lhs(std::move(lhs)),
        rhs(std::move(rhs)) {}

  BinaryOperation op;
  std::unique_ptr<ASTNode> lhs, rhs;
  Type* operand_type{};
  Type* resolved_type{};
  void accept(Visitor& v) override;
};

struct VariableExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::VariableExpression;

  VariableExpression(std::string name, SourceLocation source_location)
      : ASTNode(source_location, KIND), name(std::move(name)) {}

  std::string name;
  Type* resolved_type{};
  void accept(Visitor& v) override;
};

struct VariableAssignmentStatement : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::VariableAssignmentStatement;

  VariableAssignmentStatement(std::unique_ptr<ASTNode> place_expr,
                              std::unique_ptr<ASTNode> value_expr,
                              SourceLocation source_location)
      : ASTNode(source_location, NodeKind::VariableAssignmentStatement),
        place_expr(std::move(place_expr)),
        value_expr(std::move(value_expr)) {}

  std::unique_ptr<ASTNode> place_expr;
  std::unique_ptr<ASTNode> value_expr;
  Type* assignment_type{};
  void accept(Visitor& v) override;
};

struct VariableDeclarationStatement : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::VariableDeclarationStatement;

  VariableDeclarationStatement(
      std::string name, std::unique_ptr<ASTNode> value,
      SourceLocation source_location,
      std::unique_ptr<ASTNode> type_identifier = nullptr)
      : ASTNode(source_location, KIND),
        name(std::move(name)),
        value(std::move(value)),
        type_identifier(std::move(type_identifier)) {}

  std::string name;
  std::unique_ptr<ASTNode> value;
  std::unique_ptr<ASTNode> type_identifier;
  Type* declaration_type{};
  void accept(Visitor& v) override;
};

struct ShowStatement : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::ShowStatement;

  ShowStatement(std::unique_ptr<ASTNode> expr, SourceLocation source_location)
      : ASTNode(source_location, KIND), expr(std::move(expr)) {}

  std::unique_ptr<ASTNode> expr;
  Type* expr_type{};
  void accept(Visitor& v) override;
};

struct FunctionDeclaration : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::FunctionDeclaration;

  FunctionDeclaration(std::string name, SourceLocation source_location)
      : ASTNode(source_location, KIND), name(std::move(name)) {}

  std::string name;
  std::vector<std::unique_ptr<ASTNode>> parameters;

  std::unique_ptr<ASTNode> return_type;
  std::unique_ptr<ASTNode> statements;

  FunctionType* resolved_type{};
  void accept(Visitor& v) override;
};

struct FunctionParameterStatement : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::FunctionParameterStatement;

  FunctionParameterStatement(std::string name,
                             std::unique_ptr<ASTNode> type_identifier,
                             SourceLocation source_location)
      : ASTNode(source_location, KIND),
        name(std::move(name)),
        type_identifier(std::move(type_identifier)) {}

  std::string name;
  std::unique_ptr<ASTNode> type_identifier;
  Type* type{};
  void accept(Visitor& v) override;
};

struct Argument {
  std::unique_ptr<ASTNode> argument;
  Type* type = nullptr;
};

struct FunctionCall : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::FunctionCall;

  FunctionCall(std::string name, SourceLocation source_location)
      : ASTNode(source_location, KIND), name(std::move(name)) {}

  std::string name;
  std::vector<Argument> arguments;
  bool statement = false;
  void accept(Visitor& v) override;
};

struct Program : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::Program;

  Program() : ASTNode(SourceLocation{}, KIND) {}
  std::vector<std::unique_ptr<ASTNode>> functions;
  void accept(Visitor& v) override;
};

struct ReturnStatement : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::ReturnStatement;

  ReturnStatement(std::unique_ptr<ASTNode> expr, SourceLocation source_location)
      : ASTNode(source_location, KIND), expr(std::move(expr)) {}

  std::unique_ptr<ASTNode> expr = nullptr;
  Type* expr_type{};
  void accept(Visitor& v) override;
};

struct TypeExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::TypeExpression;

  TypeExpression(std::string name, SourceLocation source_location)
      : ASTNode(source_location, KIND), name(std::move(name)) {}

  std::string name;
  void accept(Visitor& v) override;
};

struct PointerTypeExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::PointerTypeExpression;

  PointerTypeExpression(SourceLocation source_location)
      : ASTNode(source_location, KIND) {}

  std::unique_ptr<ASTNode> base_type;
  void accept(Visitor& v) override;
};

struct SliceTypeExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::SliceTypeExpression;

  SliceTypeExpression(SourceLocation source_location,
                      std::unique_ptr<ASTNode> base_type)
      : ASTNode(source_location, KIND), base_type(std::move(base_type)) {}

  std::unique_ptr<ASTNode> base_type;
  void accept(Visitor& v) override;
};

struct ArrayTypeExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::ArrayTypeExpression;

  ArrayTypeExpression(SourceLocation source_location,
                      std::unique_ptr<ASTNode> size,
                      std::unique_ptr<ASTNode> base_type)
      : ASTNode(source_location, KIND),
        size(std::move(size)),
        base_type(std::move(base_type)) {}

  std::unique_ptr<ASTNode> size;
  std::unique_ptr<ASTNode> base_type;
  void accept(Visitor& v) override;
};

struct IntLiteralExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::IntLiteralExpression;

  IntLiteralExpression(bmp::int128_t value, SourceLocation source_location)
      : ASTNode(source_location, KIND), value(std::move(value)) {}

  bmp::int128_t value;
  Type* resolved_type{};
  void accept(Visitor& v) override;
};

struct IfStatement : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::IfStatement;
  IfStatement(SourceLocation source_location)
      : ASTNode(source_location, KIND) {}

  std::unique_ptr<ASTNode> condition;
  std::unique_ptr<ASTNode> if_then;
  std::unique_ptr<ASTNode> if_else;
  void accept(Visitor& v) override;
};

struct LoopStatement : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::LoopStatement;
  LoopStatement(SourceLocation source_location)
      : ASTNode(source_location, KIND) {}

  std::unique_ptr<ASTNode> body;
  void accept(Visitor& v) override;
};

struct BreakStatement : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::BreakStatement;
  BreakStatement(SourceLocation source_location)
      : ASTNode(source_location, KIND) {}

  void accept(Visitor& v) override;
};

struct CycleStatement : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::CycleStatement;
  CycleStatement(SourceLocation source_location)
      : ASTNode(source_location, KIND) {}

  void accept(Visitor& v) override;
};

struct UnaryExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::UnaryExpression;
  UnaryExpression(SourceLocation source_location, UnaryOperation op,
                  std::unique_ptr<ASTNode> operand)
      : ASTNode(source_location, KIND), op(op), operand(std::move(operand)) {}

  UnaryOperation op;
  std::unique_ptr<ASTNode> operand;
  Type* resolved_type{};
  void accept(Visitor& v) override;
};

struct AddressOfExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::AddressOfExpression;
  AddressOfExpression(SourceLocation source_location,
                      std::unique_ptr<ASTNode> place_expr)
      : ASTNode(source_location, KIND), place_expr(std::move(place_expr)) {}

  std::unique_ptr<ASTNode> place_expr;
  Type* place_type{};
  Type* resolved_type{};
  void accept(Visitor& v) override;
};

struct DereferenceExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::DereferenceExpression;
  DereferenceExpression(SourceLocation source_location,
                        std::unique_ptr<ASTNode> pointer)
      : ASTNode(source_location, KIND), pointer(std::move(pointer)) {}

  std::unique_ptr<ASTNode> pointer;
  Type* resolved_type{};
  void accept(Visitor& v) override;
};

struct ArrayLiteralExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::ArrayLiteralExpression;
  ArrayLiteralExpression(SourceLocation source_location)
      : ASTNode(source_location, KIND) {}

  Type* element_type{};
  Type* array_type{};
  std::vector<std::unique_ptr<ASTNode>> elements;
  void accept(Visitor& v) override;
};

struct ArrayAccessExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::ArrayAccessExpression;
  ArrayAccessExpression(SourceLocation source_location,
                        std::unique_ptr<ASTNode> place_expr,
                        std::unique_ptr<ASTNode> index_value)
      : ASTNode(source_location, KIND),
        place_expr(std::move(place_expr)),
        index_value(std::move(index_value)) {}

  Type* resolved_type{};
  Type* array_type{};
  std::unique_ptr<ASTNode> place_expr;
  std::unique_ptr<ASTNode> index_value;
  void accept(Visitor& v) override;
};

struct DotAccessExpression : public ASTNode {
  static constexpr NodeKind KIND = NodeKind::DotAccessExpression;
  DotAccessExpression(SourceLocation source_location,
                      std::unique_ptr<ASTNode> place_expr,
                      std::string identifier)
      : ASTNode(source_location, KIND),
        place_expr(std::move(place_expr)),
        identifier(std::move(identifier)) {}

  Type* resolved_type{};
  Type* place_type{};
  std::unique_ptr<ASTNode> place_expr;
  std::string identifier;
  void accept(Visitor& v) override;
};

template <class T>
auto cast(ASTNode* node) -> T* {
  assert(node->kind() == T::KIND);
  if (node->kind() != T::KIND) throw std::runtime_error("Bad AST cast");

  return static_cast<T*>(node);
}

#endif  // AST_H

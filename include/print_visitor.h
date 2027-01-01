#ifndef PRINT_VISITOR_H
#define PRINT_VISITOR_H
#include <format>
#include <magic_enum/magic_enum_format.hpp>
#include <string>

#include "ast.h"
#include "types.h"

/*
  stack based pretty printer for the AST in s-expression format

  Format is
  (Node value
    (Child value))
 */
struct PrettyPrinter {
  struct Closer {
    PrettyPrinter& printer;

    ~Closer() { printer.close_node(); }
  };

  template <class T>
  auto add_node(T name) -> Closer {
    if (depth) {
      output += std::format("\n{}", std::string(depth * 4, ' '));
    }

    output += std::format("({}", name);
    depth += 1;

    return Closer{*this};
  }

  template <class T>
  void add_value(T value) {
    output += std::format(" {}", value);
  }

  template <class T>
  void add_string_value(T value) {
    output += std::format(" \"{}\"", value);
  }

  void close_node() {
    depth -= 1;
    output += ")";
  }

  auto to_string() -> std::string { return std::move(output); }

  uint64_t depth{};
  std::string output;
};

struct PrintVisitor {
  PrettyPrinter printer;

  void print_type(Type* resolved_type,
                  const std::string& name = "ResolvedType");

  void visit(Expression* expr);
  void visit(Statement* stmt);
  void visit(FloatLiteralExpr* expr);
  void visit(IntLiteralExpr* expr);
  void visit(BinaryExpr* expr);
  void visit(VariableExpr* expr);
  void visit(VariableDeclarationStmt* stmt);
  void visit(VariableAssignmentStmt* stmt);
  void visit(ShowStmt* stmt);
  void visit(FunctionDeclarationStmt* func);
  void visit(FunctionCallExpr* call);
  void visit(ProgramStmt* program);
  void visit(ReturnStmt* ret);
  void visit(TypeExpr* ret);
  void visit(IfStmt* ifstmt);
  void visit(BlockStmt* block);
  void visit(LoopStmt* loop);
  void visit(BreakStmt* loop);
  void visit(CycleStmt* cycle);
  void visit(PointerTypeExpr* ptr);
  void visit(ArrayTypeExpr* arr);
  void visit(UnaryExpr* unary_expr);
  void visit(AddressOfExpr* addr);
  void visit(DereferenceExpr* addr);
  void visit(FunctionParameterStmt* param);
  void visit(ArrayLiteralExpr* array);
  void visit(IndexExpr* access);
  void visit(DotAccessExpr* access);
  void visit(SliceTypeExpr* slice);
  void visit(ExpressionStmt* stmt);
  void visit(Node* node);
  void visit(SliceExpr* node);
  void visit(StringLiteralExpr* node);
};

#endif  // PRINT_VISITOR_H

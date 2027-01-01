#ifndef TYPE_CHECK_VISITOR_H
#define TYPE_CHECK_VISITOR_H

#include "ast.h"
#include "context.h"
#include "types.h"

class VariableScopeStack {
 public:
  VariableScopeStack();
  auto find(const std::string& key) -> Type*;
  auto store(const std::string& key, Type* value) -> void;
  auto push() -> void;
  auto pop() -> void;

 private:
  std::vector<std::unordered_map<std::string, Type*>> _scope_map;
};

struct Pair {
  TypeKind left;
  TypeKind right;

  auto operator==(const Pair& pair) const -> bool {
    auto left = pair.left == this->left;
    auto right = pair.right == this->right;

    return right && left;
  }
};

namespace std {
template <>
struct hash<Pair> {
  auto operator()(const Pair& k) const noexcept -> std::size_t {
    std::size_t h1 = std::hash<TypeKind>{}(k.left);
    std::size_t h2 = std::hash<TypeKind>{}(k.right);

    return h1 ^ (h2 << 1);
  }
};
};  // namespace std

const std::unordered_map<Pair, TypeKind> LITERAL_PROMOTION_MAP{
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::Int8},
     TypeKind::Int8},
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::Int16},
     TypeKind::Int16},
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::Int32},
     TypeKind::Int32},
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::Int64},
     TypeKind::Int64},
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::UInt8},
     TypeKind::UInt8},
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::UInt16},
     TypeKind::UInt16},
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::UInt32},
     TypeKind::UInt32},
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::UInt64},
     TypeKind::UInt64},
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::Float32},
     TypeKind::Float32},
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::Float64},
     TypeKind::Float64},
    {Pair{.left = TypeKind::FloatLiteral, .right = TypeKind::Float32},
     TypeKind::Float32},
    {Pair{.left = TypeKind::FloatLiteral, .right = TypeKind::Float64},
     TypeKind::Float64},
    {Pair{.left = TypeKind::Int8, .right = TypeKind::IntLiteral},
     TypeKind::Int8},
    {Pair{.left = TypeKind::Int16, .right = TypeKind::IntLiteral},
     TypeKind::Int16},
    {Pair{.left = TypeKind::Int32, .right = TypeKind::IntLiteral},
     TypeKind::Int32},
    {Pair{.left = TypeKind::Int64, .right = TypeKind::IntLiteral},
     TypeKind::Int64},
    {Pair{.left = TypeKind::UInt8, .right = TypeKind::IntLiteral},
     TypeKind::UInt8},
    {Pair{.left = TypeKind::UInt16, .right = TypeKind::IntLiteral},
     TypeKind::UInt16},
    {Pair{.left = TypeKind::UInt32, .right = TypeKind::IntLiteral},
     TypeKind::UInt32},
    {Pair{.left = TypeKind::UInt64, .right = TypeKind::IntLiteral},
     TypeKind::UInt64},
    {Pair{.left = TypeKind::Float32, .right = TypeKind::IntLiteral},
     TypeKind::Float32},
    {Pair{.left = TypeKind::Float64, .right = TypeKind::IntLiteral},
     TypeKind::Float64},
    {Pair{.left = TypeKind::Float32, .right = TypeKind::FloatLiteral},
     TypeKind::Float32},
    {Pair{.left = TypeKind::Float64, .right = TypeKind::FloatLiteral},
     TypeKind::Float64},
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::FloatLiteral},
     TypeKind::FloatLiteral},
    {Pair{.left = TypeKind::FloatLiteral, .right = TypeKind::IntLiteral},
     TypeKind::FloatLiteral},
    {Pair{.left = TypeKind::IntLiteral, .right = TypeKind::IntLiteral},
     TypeKind::IntLiteral},
    {Pair{.left = TypeKind::FloatLiteral, .right = TypeKind::FloatLiteral},
     TypeKind::FloatLiteral},
};

class TypeCheckVisitor {
 public:
  TypeCheckVisitor(Context* context) : context(context) {}

  void visit_statement(Statement* stmt);
  void visit_statement(ProgramStmt* prog);
  void visit_statement(FunctionDeclarationStmt* fn);
  void visit_statement(VariableDeclarationStmt* decl);
  void visit_statement(IfStmt* ifstmt);
  void visit_statement(BlockStmt* elseifstmt);
  void visit_statement(VariableAssignmentStmt* var);
  void visit_statement(ShowStmt* show);
  void visit_statement(ReturnStmt* ret);
  void visit_statement(LoopStmt* loop);
  void visit_statement(BreakStmt* brk);
  void visit_statement(CycleStmt* cycle);
  void visit_statement(FunctionParameterStmt* param);

  void check_expr(Expression* expr, Type* expected);
  void check_expr(IntLiteralExpr* node, Type* expected);
  void check_expr(TypeExpr* node, Type* expected);
  void check_expr(PointerTypeExpr* node, Type* expected);
  void check_expr(ArrayTypeExpr* node, Type* expected);
  void check_expr(FunctionCallExpr* node, Type* expected);
  void check_expr(VariableExpr* node, Type* expected);
  void check_expr(BinaryExpr* node, Type* expected);
  void check_expr(FloatLiteralExpr* node, Type* expected);
  void check_expr(UnaryExpr* node, Type* expected);
  void check_expr(AddressOfExpr* node, Type* expected);
  void check_expr(DereferenceExpr* node, Type* expected);
  void check_expr(ArrayLiteralExpr* node, Type* expected);
  void check_expr(IndexExpr* node, Type* expected);
  void check_expr(DotAccessExpr* node, Type* expected);
  void check_expr(SliceTypeExpr* node, Type* expected);
  void check_expr(SliceExpr* node, Type* expected);
  void check_expr(StringLiteralExpr* node, Type* expected);

  void check_func_args(FunctionCallExpr* call, FunctionType* target_func);

  auto infer_expr(Expression* expr) -> Type*;
  auto infer_expr(IntLiteralExpr* node) -> Type*;
  auto infer_expr(TypeExpr* node) -> Type*;
  auto infer_expr(PointerTypeExpr* node) -> Type*;
  auto infer_expr(ArrayTypeExpr* node) -> Type*;
  auto infer_expr(ArrayLiteralExpr* node) -> Type*;
  auto infer_expr(FunctionCallExpr* node) -> Type*;
  auto infer_expr(VariableExpr* node) -> Type*;
  auto infer_expr(BinaryExpr* node) -> Type*;
  auto infer_expr(FloatLiteralExpr* node) -> Type*;
  auto infer_expr(UnaryExpr* node) -> Type*;
  auto infer_expr(AddressOfExpr* node) -> Type*;
  auto infer_expr(DereferenceExpr* node) -> Type*;
  auto infer_expr(IndexExpr* node) -> Type*;
  auto infer_expr(DotAccessExpr* node) -> Type*;
  auto infer_expr(SliceTypeExpr* node) -> Type*;
  auto infer_expr(SliceExpr* node) -> Type*;
  auto infer_expr(StringLiteralExpr* node) -> Type*;

  auto block_statement(std::vector<std::unique_ptr<Statement>>& statements)
      -> void;

  /// Always resolves to non-literal concrete type
  /// by defaulting literals and pushing them back down.
  /// This is basically the "YOU NEED TO RESOLVE NOW" wrapper.
  auto infer_expr_top_level(Expression* expr) -> Type*;

  auto resolve_literal_pair(const BinaryExpr* bin, Type** left, Type** right)
      -> Type*;
  auto infer_array_access(IndexExpr* node) -> Type*;
  auto infer_slice_expr(SliceExpr* node) -> Type*;

  VariableScopeStack variable_scope_stack;
  std::unordered_map<std::string, Type*> function_map;
  FunctionDeclarationStmt* current_function{};
  uint32_t loop_depth;

  Context* context;
};

auto verify_place_expr(Expression* place_expr, std::string_view message)
    -> void;

#endif  // TYPE_CHECK_VISITOR_H

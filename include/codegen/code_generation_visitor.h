#ifndef CODE_GENERATION_VISITOR_H
#define CODE_GENERATION_VISITOR_H

#include <llvm/ADT/APFloat.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/Verifier.h>

#include <optional>

#include "ast.h"
#include "context.h"

struct LoopBlocks {
  llvm::BasicBlock* body = nullptr;
  llvm::BasicBlock* end = nullptr;
};

class LoopBlockStack {
 public:
  auto push(LoopBlocks loop_blocks) -> void;
  auto pop() -> void;
  auto back() -> std::optional<LoopBlocks>;

 private:
  std::vector<LoopBlocks> _loop_stack;
};

bool is_aggregate_type(Type* type);

class CodegenVisitor {
 public:
  CodegenVisitor(Context* context);
  virtual ~CodegenVisitor() = default;
  void visit(Statement* stmt);
  void visit(ProgramStmt* stmt);
  void visit(FunctionDeclarationStmt* stmt);
  void visit(VariableDeclarationStmt* stmt);
  void visit(VariableAssignmentStmt* stmt);
  void visit(ShowStmt* stmt);
  void visit(ReturnStmt* stmt);
  void visit(IfStmt* stmt);
  void visit(BlockStmt* stmt);
  void visit(LoopStmt* stmt);
  void visit(BreakStmt* stmt);
  void visit(CycleStmt* stmt);
  void visit(FunctionParameterStmt* stmt);
  void visit(ExpressionStmt* stmt);

  auto emit_value(Expression* expr) -> llvm::Value*;
  auto emit_value(FunctionCallExpr* expr) -> llvm::Value*;
  auto emit_value(IntLiteralExpr* expr) -> llvm::Value*;
  auto emit_value(BinaryExpr* expr) -> llvm::Value*;
  auto emit_value(FloatLiteralExpr* expr) -> llvm::Value*;
  auto emit_value(VariableExpr* expr) -> llvm::Value*;
  auto emit_value(UnaryExpr* expr) -> llvm::Value*;
  auto emit_value(AddressOfExpr* expr) -> llvm::Value*;
  auto emit_value(DereferenceExpr* expr) -> llvm::Value*;
  auto emit_value(ArrayLiteralExpr* expr) -> llvm::Value*;
  auto emit_value(IndexExpr* expr) -> llvm::Value*;
  auto emit_value(DotAccessExpr* expr) -> llvm::Value*;

  void emit_aggregate(Expression* expr, llvm::Value* destination);
  void emit_aggregate(ArrayLiteralExpr* node, llvm::Value* destination);
  void emit_aggregate(AddressOfExpr* node, llvm::Value* destination);
  void emit_aggregate(VariableExpr* node, llvm::Value* destination);
  void emit_aggregate(SliceExpr* node, llvm::Value* destination);
  void emit_aggregate(StringLiteralExpr* node, llvm::Value* destination);

  auto emit_address(Expression* expr) -> llvm::Value*;
  auto emit_index_address(Type* place_type, Expression* place_expr,
                          llvm::Value* index) -> llvm::Value*;
  void emit_bounds_check(SliceType* slice_type, Expression* place_expr,
                         llvm::Value* index, llvm::Value* len,
                         bool slice_end = false);

  void emit_and_store(Type* value_type, Expression* expr,
                      llvm::Value* destination);

  // llvm helpers
  auto create_alloca(llvm::Type* type, llvm::Value* array_size = nullptr,
                     const llvm::Twine& name = "") -> llvm::AllocaInst*;

  auto get_llvm_type(SourceLocation source_location, Type* type) -> llvm::Type*;
  void compile();
  void output_llvm(const std::string_view filename);

  enum class SliceField : uint8_t { Ptr, Length };
  auto get_slice_field(SliceType* slice_type, Expression* place_expr,
                       SliceField field) -> llvm::Value*;

  auto emit_slice_field(SourceLocation* source_location, SliceType* slice_type,
                        llvm::Value* alloca, SliceField field) -> llvm::Value*;

  // auto checked_index() -> llvm::Value*;

  std::unique_ptr<llvm::LLVMContext> llvm_context;
  std::unique_ptr<llvm::Module> llvm_module;
  std::unique_ptr<llvm::IRBuilder<>> llvm_builder;

  std::unordered_map<std::string, llvm::Value*> named_values;
  llvm::Function* current_function = nullptr;

  LoopBlockStack loop_block_stack;
  Context* context;
};

#endif  // CODE_GENERATION_VISITOR_H

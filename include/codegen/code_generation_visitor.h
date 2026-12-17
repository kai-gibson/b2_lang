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
#include "visitor.h"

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

class CodegenVisitor : public Visitor {
 public:
  CodegenVisitor(Context* context);
  virtual ~CodegenVisitor() = default;
  void visit(BinaryExpression& expr) override;
  void visit(FloatLiteralExpression& expr) override;
  void visit(VariableExpression& expr) override;
  void visit(Program& expr) override;
  void visit(VariableDeclarationStatement& stmt) override;
  void visit(VariableAssignmentStatement& stmt) override;
  void visit(ShowStatement& stmt) override;
  void visit(FunctionDeclaration& stmt) override;
  void visit(FunctionCall& stmt) override;
  void visit(ReturnStatement& stmt) override;
  void visit(TypeExpression& stmt) override;
  void visit(IntLiteralExpression& stmt) override;
  void visit(IfStatement& stmt) override;
  void visit(BlockStatement& block_stmt) override;
  void visit(LoopStatement& loop) override;
  void visit(BreakStatement& brk) override;
  void visit(CycleStatement& cycle) override;
  void visit(PointerTypeExpression& ptr) override;
  void visit(UnaryExpression& unary_expr) override;
  void visit(AddressOfExpression& addr) override;
  void visit(DereferenceExpression& addr) override;
  void visit(FunctionParameterStatement& param) override;
  void visit(ArrayTypeExpression& arr) override;
  void visit(ArrayLiteralExpression& array) override;
  void visit(ArrayAccessExpression& access) override;
  void visit(DotAccessExpression& access) override;
  void visit(SliceTypeExpression& slice) override;

  void store_slice_from_array(llvm::Value* slice_alloca, SliceType* slice_type,
                              uint64_t size, ASTNode& value);

  void emit_and_store(Type* value_type, ASTNode* node,
                      llvm::Value* destination);
  void emit_aggregate(ASTNode* node, llvm::Value* destination);
  void emit_aggregate(ArrayLiteralExpression* node, llvm::Value* destination);
  void emit_aggregate(AddressOfExpression* node, llvm::Value* destination);
  void emit_aggregate(VariableExpression* node, llvm::Value* destination);

  void emit_array_stores(llvm::Value* target, ArrayLiteralExpression& array);
  auto emit_address(ASTNode* addr) -> llvm::Value*;

  auto emit_value(ASTNode* node) -> llvm::Value*;

  auto emit(ASTNode& expr) -> llvm::Value*;
  void compile();
  void output_llvm(const std::string_view filename);
  auto get_llvm_type(SourceLocation source_location, Type* type) -> llvm::Type*;

  auto emit_array_access_address(ArrayAccessExpression* access) -> llvm::Value*;

  auto create_alloca(llvm::Type* type, llvm::Value* array_size = nullptr,
                     const llvm::Twine& name = "") -> llvm::AllocaInst*;

  std::unique_ptr<llvm::LLVMContext> llvm_context;
  std::unique_ptr<llvm::Module> llvm_module;
  std::unique_ptr<llvm::IRBuilder<>> llvm_builder;

  std::unordered_map<std::string, llvm::Value*> named_values;
  llvm::Function* current_function = nullptr;

  LoopBlockStack loop_block_stack;
  Context* context;

 private:
  llvm::Value* result;
};

#endif  // CODE_GENERATION_VISITOR_H

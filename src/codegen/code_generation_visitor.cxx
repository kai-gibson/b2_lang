#include "codegen/code_generation_visitor.h"

#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Verifier.h>

#include <fstream>
#include <optional>

#include "codegen/operation_map.h"
#include "compile_error.h"
#include "compiler.h"

auto LoopBlockStack::push(LoopBlocks loop_blocks) -> void {
  _loop_stack.emplace_back(loop_blocks);
}

auto LoopBlockStack::pop() -> void { _loop_stack.pop_back(); }

auto LoopBlockStack::back() -> std::optional<LoopBlocks> {
  if (_loop_stack.size() > 0) {
    return std::optional<LoopBlocks>{_loop_stack.back()};
  } else {
    return std::nullopt;
  }
}

CodegenVisitor::CodegenVisitor(Context* context) : context(context) {
  llvm_context = std::make_unique<llvm::LLVMContext>();
  llvm_module = std::make_unique<llvm::Module>("my_module", *llvm_context);
  llvm_builder = std::make_unique<llvm::IRBuilder<>>(*llvm_context);

  auto* printf_type =
      llvm::FunctionType::get(llvm::Type::getInt32Ty(*llvm_context),
                              {llvm::PointerType::get(*llvm_context, 0)}, true);
  auto* dprintf_type =
      llvm::FunctionType::get(llvm::Type::getInt32Ty(*llvm_context),
                              {llvm::Type::getInt32Ty(*llvm_context),
                               llvm::PointerType::get(*llvm_context, 0)},
                              true);

  auto* abort_type =
      llvm::FunctionType::get(llvm::Type::getVoidTy(*llvm_context), {});

  llvm::Function::Create(printf_type, llvm::Function::ExternalLinkage, "printf",
                         *llvm_module);
  llvm::Function::Create(abort_type, llvm::Function::ExternalLinkage, "abort",
                         *llvm_module);
  llvm::Function::Create(dprintf_type, llvm::Function::ExternalLinkage,
                         "dprintf", *llvm_module);
}

void CodegenVisitor::visit(Statement* stmt) {
  switch (stmt->stmt_kind) {
    case StatementKind::Program:
      visit(cast_stmt<ProgramStmt>(stmt));
      return;
    case StatementKind::FunctionDeclaration:
      visit(cast_stmt<FunctionDeclarationStmt>(stmt));
      return;
    case StatementKind::VariableAssignment:
      visit(cast_stmt<VariableAssignmentStmt>(stmt));
      return;
    case StatementKind::VariableDeclaration:
      visit(cast_stmt<VariableDeclarationStmt>(stmt));
      return;
    case StatementKind::Show:
      visit(cast_stmt<ShowStmt>(stmt));
      return;
    case StatementKind::Return:
      visit(cast_stmt<ReturnStmt>(stmt));
      return;
    case StatementKind::If:
      visit(cast_stmt<IfStmt>(stmt));
      return;
    case StatementKind::Block:
      visit(cast_stmt<BlockStmt>(stmt));
      return;
    case StatementKind::Loop:
      visit(cast_stmt<LoopStmt>(stmt));
      return;
    case StatementKind::Break:
      visit(cast_stmt<BreakStmt>(stmt));
      return;
    case StatementKind::Cycle:
      visit(cast_stmt<CycleStmt>(stmt));
      return;
    case StatementKind::FunctionParameter:
      visit(cast_stmt<FunctionParameterStmt>(stmt));
      return;
    case StatementKind::Expression:
      visit(cast_stmt<ExpressionStmt>(stmt));
      return;
  }
}

void CodegenVisitor::visit(ExpressionStmt* stmt) {
  auto _ = emit_value(stmt->expr.get());
}

auto CodegenVisitor::emit_value(Expression* expr) -> llvm::Value* {
  switch (expr->expr_kind) {
    case ExpressionKind::FunctionCall:
      return emit_value(cast_expr<FunctionCallExpr>(expr));
    case ExpressionKind::IntLiteral:
      return emit_value(cast_expr<IntLiteralExpr>(expr));
    case ExpressionKind::Binary:
      return emit_value(cast_expr<BinaryExpr>(expr));
    case ExpressionKind::FloatLiteral:
      return emit_value(cast_expr<FloatLiteralExpr>(expr));
    case ExpressionKind::Variable:
      return emit_value(cast_expr<VariableExpr>(expr));
    case ExpressionKind::Unary:
      return emit_value(cast_expr<UnaryExpr>(expr));
    case ExpressionKind::AddressOf:
      return emit_value(cast_expr<AddressOfExpr>(expr));
    case ExpressionKind::Dereference:
      return emit_value(cast_expr<DereferenceExpr>(expr));
    case ExpressionKind::ArrayLiteral:
      return emit_value(cast_expr<ArrayLiteralExpr>(expr));
    case ExpressionKind::ArrayAccess:
      return emit_value(cast_expr<IndexExpr>(expr));
    case ExpressionKind::DotAccess:
      return emit_value(cast_expr<DotAccessExpr>(expr));

    case ExpressionKind::StringLiteral:
    case ExpressionKind::Slice:
      throw CodegenError(expr->source_location,
                         "Can't emit value from aggregate node {}",
                         expr->expr_kind);
    case ExpressionKind::Type:
    case ExpressionKind::SliceType:
    case ExpressionKind::PointerType:
    case ExpressionKind::ArrayType:
      throw CodegenError(expr->source_location,
                         "Can't emit a codegen value from type expression {}",
                         expr->expr_kind);
  }
}

auto CodegenVisitor::get_llvm_type(SourceLocation source_location, Type* type)
    -> llvm::Type* {
  if (type == nullptr)
    throw CodegenError(source_location,
                       "Found a defaulted type ID... track this down",
                       type->kind());

  switch (type->kind()) {
    case TypeKind::Bool:
      return llvm::Type::getInt1Ty(*llvm_context);
    case TypeKind::Int8:
      return llvm::Type::getInt8Ty(*llvm_context);
    case TypeKind::Int16:
      return llvm::Type::getInt16Ty(*llvm_context);
    case TypeKind::Int32:
      return llvm::Type::getInt32Ty(*llvm_context);
    case TypeKind::Int64:
      return llvm::Type::getInt64Ty(*llvm_context);
    case TypeKind::UInt8:
      return llvm::Type::getInt8Ty(*llvm_context);
    case TypeKind::UInt16:
      return llvm::Type::getInt16Ty(*llvm_context);
    case TypeKind::UInt32:
      return llvm::Type::getInt32Ty(*llvm_context);
    case TypeKind::UInt64:
      return llvm::Type::getInt64Ty(*llvm_context);
    case TypeKind::Float32:
      return llvm::Type::getFloatTy(*llvm_context);
    case TypeKind::Float64:
      return llvm::Type::getDoubleTy(*llvm_context);
    case TypeKind::Pointer:
      return llvm::PointerType::getUnqual(*llvm_context);
    case TypeKind::Unit:
      return llvm::Type::getVoidTy(*llvm_context);
    case TypeKind::Function: {
      auto func = cast<FunctionType>(type);
      std::vector<llvm::Type*> params;
      for (const auto p : func->parameters) {
        params.push_back(get_llvm_type(source_location, p));
      }

      return llvm::FunctionType::get(
          get_llvm_type(source_location, func->return_type), params, false);
    }

    case TypeKind::Array: {
      auto arr = cast<ArrayType>(type);
      return llvm::ArrayType::get(get_llvm_type(source_location, arr->base),
                                  arr->size);
    }

    case TypeKind::Slice: {
      std::vector<llvm::Type*> members = {
          llvm::PointerType::getUnqual(*llvm_context),
          llvm::Type::getInt64Ty(*llvm_context)};

      return llvm::StructType::get(*llvm_context, members);
    }

    case TypeKind::String:
      throw CodegenError(source_location,
                         "LLVMTYPE Datatype {} not implemented", type->kind());
    case TypeKind::IntLiteral:
    case TypeKind::FloatLiteral:
      throw CodegenError(source_location,
                         "Datatype {} should not survive until codegen",
                         type->kind());
  }
}

void CodegenVisitor::compile() {
  if (llvm::verifyModule(*llvm_module, &llvm::errs())) {
    throw std::runtime_error("LLVM IR errors detected. See output");
  }

  compiler::emit_object_file(*llvm_module, "output.o");
  compiler::link("output.o", "output");
}

void CodegenVisitor::output_llvm(const std::string_view filename) {
  this->llvm_module->print(llvm::errs(), nullptr);

  auto outfile = std::format("{}.ll", filename);
  std::ofstream ofs(outfile);
  std::error_code EC;
  llvm::raw_fd_ostream file(outfile, EC, llvm::sys::fs::OF_None);

  if (!EC) {
    this->llvm_module->print(file, nullptr);
    file.close();
  } else {
    llvm::errs() << "Error opening file: " << EC.message() << "\n";
  }
}

void CodegenVisitor::visit(VariableDeclarationStmt* stmt) {
  auto* exists = named_values[stmt->name];
  if (exists) {
    throw CodegenError(
        stmt->source_location,
        "Cannot declare same variable twice; use `set x = 1` to modify "
        "value");
  }

  if (!stmt->declaration_type) {
    throw CodegenError(stmt->source_location,
                       "Unable to resolve variable type");
  }

  auto type = get_llvm_type(stmt->source_location, stmt->declaration_type);
  auto* alloca = create_alloca(type, nullptr, stmt->name);
  named_values[stmt->name] = alloca;

  emit_and_store(stmt->declaration_type, stmt->value.get(), alloca);
  return;
}

void CodegenVisitor::visit(VariableAssignmentStmt* stmt) {
  auto place_expr = emit_address(stmt->place_expr.get());
  emit_and_store(stmt->assignment_type, stmt->value_expr.get(), place_expr);
  return;
}

auto CodegenVisitor::emit_value(BinaryExpr* expr) -> llvm::Value* {
  auto l = emit_value(expr->lhs.get());
  auto r = emit_value(expr->rhs.get());

  if (!l || !r) {
    throw CodegenError(expr->source_location,
                       "codegen failed on BinaryExpression");
  }

  if (!expr->resolved_type) {
    throw CodegenError(expr->source_location,
                       "Couldn't resolve type for binary expression");
  }

  if (expr->resolved_type->kind() == TypeKind::Bool) {
    if (!expr->operand_type) {
      throw CodegenError(expr->source_location,
                         "Couldn't resolve type for boolean expression");
    }
  }

  return emit_binary(*llvm_builder, *expr, l, r);
}

auto CodegenVisitor::emit_value(FloatLiteralExpr* expr) -> llvm::Value* {
  if (expr->resolved_type->kind() == TypeKind::Float64) {
    return llvm::ConstantFP::get(*llvm_context, llvm::APFloat(expr->value));
  } else {
    return llvm::ConstantFP::get(
        *llvm_context, llvm::APFloat(static_cast<float>(expr->value)));
  }
}

auto CodegenVisitor::emit_value(IntLiteralExpr* expr) -> llvm::Value* {
  if (is_float(expr->resolved_type)) {
    switch (expr->resolved_type->kind()) {
      case TypeKind::Float32: {
        return llvm::ConstantFP::get(
            *llvm_context, llvm::APFloat(expr->value.convert_to<float>()));
      }
      case TypeKind::Float64: {
        return llvm::ConstantFP::get(
            *llvm_context, llvm::APFloat(expr->value.convert_to<double>()));
      }
      default:
        throw CodegenError(expr->source_location, "is_float is busted");
    }
  }

  int32_t num_bits{};
  switch (expr->resolved_type->kind()) {
    case TypeKind::Int8:
    case TypeKind::UInt8:
      num_bits = 8;
      break;
    case TypeKind::Int16:
    case TypeKind::UInt16:
      num_bits = 16;
      break;
    case TypeKind::Int32:
    case TypeKind::UInt32:
      num_bits = 32;
      break;
    case TypeKind::Int64:
    case TypeKind::UInt64:
      num_bits = 64;
      break;
    default:
      throw CodegenError(expr->source_location,
                         "Got a non integer type inside int literal codegen.");
  }

  bool is_signed{};
  switch (expr->resolved_type->kind()) {
    case TypeKind::Int8:
    case TypeKind::Int16:
    case TypeKind::Int32:
    case TypeKind::Int64:
      is_signed = true;
      break;
    case TypeKind::UInt8:
    case TypeKind::UInt16:
    case TypeKind::UInt32:
    case TypeKind::UInt64:
      is_signed = false;
      break;
    default:
      throw CodegenError(expr->source_location,
                         "Got a non integer type inside int literal codegen.");
  }

  return llvm::ConstantInt::get(
      *llvm_context,
      llvm::APInt(num_bits, expr->value.convert_to<uint64_t>(), is_signed));
}

auto CodegenVisitor::emit_value(VariableExpr* expr) -> llvm::Value* {
  auto* alloca = named_values[expr->name];
  if (!alloca) {
    throw CodegenError(expr->source_location, "Unknown variable name: {}",
                       expr->name);
  }

  if (!expr->resolved_type) {
    throw CodegenError(expr->source_location,
                       "Unable to resolve variable expression type");
  }

  auto type = get_llvm_type(expr->source_location, expr->resolved_type);

  return llvm_builder->CreateLoad(type, alloca, expr->name);
}

void CodegenVisitor::visit(ProgramStmt* stmt) {
  for (auto& func : stmt->functions) {
    visit(func.get());
  }
}

void CodegenVisitor::visit(ShowStmt* stmt) {
  llvm::Constant* fmt;

  if (stmt->expr_type->kind() == TypeKind::Slice) {
    auto slice_type = cast<SliceType>(stmt->expr_type);
    if (slice_type->base->kind() != TypeKind::UInt8) {
      throw CodegenError(stmt->source_location,
                         "Show not implemented for slices");
    }

    fmt = llvm_builder->CreateGlobalStringPtr("%.*s\n", "fmt");
    auto* printf_fn = llvm_module->getFunction("printf");

    llvm::Value* place{};
    if (stmt->expr->expr_kind == ExpressionKind::Slice) {
      auto slice_expr = cast_expr<SliceExpr>(stmt->expr.get());
      auto llvm_type =
          get_llvm_type(stmt->expr->source_location, stmt->expr_type);
      auto tmp = create_alloca(llvm_type, nullptr, "slice.tmp");

      emit_aggregate(slice_expr, tmp);
      place = tmp;
    } else {
      place = emit_address(stmt->expr.get());
    }

    auto ptr = emit_slice_field(&stmt->expr->source_location, slice_type, place,
                                SliceField::Ptr);
    auto len = emit_slice_field(&stmt->expr->source_location, slice_type, place,
                                SliceField::Length);
    llvm_builder->CreateCall(printf_fn->getFunctionType(), printf_fn,
                             {fmt, len, ptr});
    return;
  }

  switch (stmt->expr_type->kind()) {
    case TypeKind::Int8:
      fmt = llvm_builder->CreateGlobalStringPtr("%hhd\n", "fmt");
      break;
    case TypeKind::UInt8:
      fmt = llvm_builder->CreateGlobalStringPtr("%lli\n", "fmt");
      break;
    case TypeKind::Int16:
      fmt = llvm_builder->CreateGlobalStringPtr("%hd\n", "fmt");
      break;
    case TypeKind::UInt16:
      fmt = llvm_builder->CreateGlobalStringPtr("%hi\n", "fmt");
      break;
    case TypeKind::Int32:
    case TypeKind::Bool:
      fmt = llvm_builder->CreateGlobalStringPtr("%d\n", "fmt");
      break;
    case TypeKind::UInt32:
      fmt = llvm_builder->CreateGlobalStringPtr("%i\n", "fmt");
      break;
    case TypeKind::Int64:
      fmt = llvm_builder->CreateGlobalStringPtr("%lld\n", "fmt");
      break;
    case TypeKind::UInt64:
      fmt = llvm_builder->CreateGlobalStringPtr("%lli\n", "fmt");
      break;
    case TypeKind::Pointer:
      fmt = llvm_builder->CreateGlobalStringPtr("%p\n", "fmt");
      break;
    case TypeKind::Float32:
    case TypeKind::Float64:
      fmt = llvm_builder->CreateGlobalStringPtr("%f\n", "fmt");
      break;
    default:
      throw CodegenError(stmt->source_location,
                         "Show isn't implemented for type: {}",
                         stmt->expr_type->kind());
  }

  auto* printf_fn = llvm_module->getFunction("printf");

  auto result = emit_value(stmt->expr.get());
  llvm_builder->CreateCall(printf_fn->getFunctionType(), printf_fn,
                           {fmt, result});
}

void CodegenVisitor::visit(FunctionDeclarationStmt* stmt) {
  named_values.clear();

  if (stmt->resolved_type->return_type == nullptr) {
    throw CodegenError(stmt->source_location,
                       "Return type not resolved for function {}", stmt->name);
  }

  // build vec of param types - don't emit them yet
  std::vector<llvm::Type*> params;
  for (auto& p : stmt->parameters) {
    auto param = cast_stmt<FunctionParameterStmt>(p.get());
    params.push_back(get_llvm_type(param->source_location, param->type));
  }

  auto func_type = llvm::FunctionType::get(
      get_llvm_type(stmt->source_location, stmt->resolved_type->return_type),
      params, false);

  auto* func = llvm::Function::Create(
      func_type, llvm::Function::ExternalLinkage, stmt->name, *llvm_module);

  this->current_function = func;
  auto* entry = llvm::BasicBlock::Create(*llvm_context, "entry", func);
  llvm_builder->SetInsertPoint(entry);

  // produce llvm::Value's for each argument and store them in the named_values
  for (size_t index = 0; index < func->arg_size(); index++) {
    auto param =
        cast_stmt<FunctionParameterStmt>(stmt->parameters.at(index).get());

    auto arg = func->getArg(index);
    arg->setName(param->name);

    auto alloca = create_alloca(arg->getType(), nullptr, param->name + ".addr");
    llvm_builder->CreateStore(arg, alloca);

    this->named_values[param->name] = alloca;
  }

  visit(stmt->statements.get());
  auto return_type = stmt->resolved_type->return_type;

  // if a unit func has no return, add one
  if (return_type == context->type_interner.get_unit()) {
    if (llvm_builder->GetInsertBlock() != nullptr &&
        llvm_builder->GetInsertBlock()->getTerminator() == nullptr) {
      llvm_builder->CreateRetVoid();
    }
  }
}

void CodegenVisitor::visit(ReturnStmt* ret) {
  if (ret->expr != nullptr) {
    auto value = emit_value(ret->expr.get());

    llvm_builder->CreateRet(value);
  } else {
    llvm_builder->CreateRetVoid();
  }
}

auto CodegenVisitor::emit_value(FunctionCallExpr* expr) -> llvm::Value* {
  auto* fn = llvm_module->getFunction(expr->name);
  if (!fn) {
    throw CodegenError(expr->source_location, "Function {} does not exist",
                       expr->name);
  }

  std::vector<llvm::Value*> args;
  args.reserve(expr->arguments.size());

  for (const auto& arg : expr->arguments) {
    llvm::Value* value = nullptr;

    // aggregates need a temporary allocated
    if (is_aggregate_type(arg.type)) {
      auto llvm_type = get_llvm_type(arg.argument->source_location, arg.type);
      auto tmp = create_alloca(llvm_type, nullptr, "agg.tmp");

      emit_aggregate(arg.argument.get(), tmp);
      value = llvm_builder->CreateLoad(llvm_type, tmp);
    } else {
      value = emit_value(arg.argument.get());
    }

    args.push_back(value);
  }

  return llvm_builder->CreateCall(fn->getFunctionType(), fn, args);
}

void CodegenVisitor::visit(IfStmt* if_stmt) {
  auto cond = emit_value(if_stmt->condition.get());

  if (if_stmt->if_else) {
    auto* if_then =
        llvm::BasicBlock::Create(*llvm_context, "if.then", current_function);

    auto* if_else =
        llvm::BasicBlock::Create(*llvm_context, "if.else", current_function);

    auto* if_end =
        llvm::BasicBlock::Create(*llvm_context, "if.end", current_function);

    llvm_builder->CreateCondBr(cond, if_then, if_else);
    llvm_builder->SetInsertPoint(if_then);

    visit(if_stmt->if_then.get());

    llvm_builder->SetInsertPoint(if_else);
    visit(if_stmt->if_else.get());

    if (llvm_builder->GetInsertBlock() != nullptr) {
      if (!llvm_builder->GetInsertBlock()->getTerminator()) {
        llvm_builder->CreateBr(if_end);
      }
    }

    // if if_end isn't referenced, just get rid of it
    if (if_end->hasNPredecessors(0)) {
      if_end->eraseFromParent();
      llvm_builder->ClearInsertionPoint();
    } else {
      llvm_builder->SetInsertPoint(if_end);
    }

  } else {
    auto* if_then =
        llvm::BasicBlock::Create(*llvm_context, "if.then", current_function);

    auto* if_end =
        llvm::BasicBlock::Create(*llvm_context, "if.end", current_function);

    llvm_builder->CreateCondBr(cond, if_then, if_end);
    llvm_builder->SetInsertPoint(if_then);

    visit(if_stmt->if_then.get());

    if (!llvm_builder->GetInsertBlock()->getTerminator()) {
      llvm_builder->CreateBr(if_end);
    }

    // if if_end isn't referenced, just get rid of it
    if (if_end->hasNPredecessors(0)) {
      if_end->eraseFromParent();
      llvm_builder->ClearInsertionPoint();
    } else {
      llvm_builder->SetInsertPoint(if_end);
    }
  }
}

void CodegenVisitor::visit(BlockStmt* block) {
  for (const auto& stmt : block->statements) {
    if (llvm_builder->GetInsertBlock() != nullptr) {
      visit(stmt.get());
    }
  }
}

void CodegenVisitor::visit(LoopStmt* loop) {
  auto loop_body =
      llvm::BasicBlock::Create(*llvm_context, "loop.body", current_function);
  auto loop_end =
      llvm::BasicBlock::Create(*llvm_context, "loop.end", current_function);
  loop_block_stack.push(LoopBlocks{.body = loop_body, .end = loop_end});

  llvm_builder->CreateBr(loop_body);
  llvm_builder->SetInsertPoint(loop_body);

  visit(loop->body.get());

  // reset to start of loop body
  llvm_builder->CreateBr(loop_body);

  llvm_builder->SetInsertPoint(loop_end);

  loop_block_stack.pop();
}

void CodegenVisitor::visit(BreakStmt* brk) {
  auto current_loop_block = loop_block_stack.back();
  if (!current_loop_block.has_value()) {
    throw CodegenError(brk->source_location, "Break codegen hit without loop");
  }
  llvm_builder->CreateBr(current_loop_block->end);
}

void CodegenVisitor::visit(CycleStmt* cycle) {
  auto current_loop_block = loop_block_stack.back();
  if (!current_loop_block.has_value()) {
    throw CodegenError(cycle->source_location,
                       "Cycle codegen hit without loop");
  }
  llvm_builder->CreateBr(current_loop_block->body);
}

auto CodegenVisitor::emit_value(UnaryExpr* unary_expr) -> llvm::Value* {
  auto operand = emit_value(unary_expr->operand.get());

  return emit_unary(*llvm_builder, *unary_expr, operand);
}

auto CodegenVisitor::emit_value(AddressOfExpr* addr) -> llvm::Value* {
  return emit_address(addr->place_expr.get());
}

auto CodegenVisitor::emit_value(DereferenceExpr* deref) -> llvm::Value* {
  auto type = get_llvm_type(deref->source_location, deref->resolved_type);
  return llvm_builder->CreateLoad(type, emit_address(deref));
}

auto CodegenVisitor::emit_value(ArrayLiteralExpr* array) -> llvm::Value* {
  throw std::runtime_error("Not implemented");
}

void CodegenVisitor::visit(FunctionParameterStmt* param) {
  auto* exists = named_values[param->name];
  if (exists) {
    throw CodegenError(
        param->source_location,
        "Cannot declare same variable twice; use `set x = 1` to modify "
        "value");
  }

  if (!param->type) {
    throw CodegenError(param->source_location,
                       "Unable to resolve parameter type");
  }

  auto type = get_llvm_type(param->source_location, param->type);
  auto* alloca = create_alloca(type, nullptr, param->name);

  named_values[param->name] = alloca;
  return;
}

auto CodegenVisitor::emit_address(Expression* expr) -> llvm::Value* {
  switch (expr->expr_kind) {
    case ExpressionKind::Dereference: {
      auto addr = cast_expr<DereferenceExpr>(expr);
      return emit_value(addr->pointer.get());
    }
    case ExpressionKind::Variable: {
      auto addr = cast_expr<VariableExpr>(expr);
      auto* alloca = named_values[addr->name];
      if (!alloca) {
        throw CodegenError(addr->source_location, "Unknown variable name: {}",
                           addr->name);
      }
      return alloca;
    }
    case ExpressionKind::ArrayAccess: {
      auto access = cast_expr<IndexExpr>(expr);
      auto index = emit_value(access->index_value.get());
      return emit_index_address(access->place_type, access->place_expr.get(),
                                index);
    }
    case ExpressionKind::Slice: {
      auto slice_expr = cast_expr<SliceExpr>(expr);
      auto llvm_type =
          get_llvm_type(slice_expr->source_location, slice_expr->resolved_type);
      auto tmp = create_alloca(llvm_type, nullptr, "slice.tmp");

      emit_aggregate(slice_expr, tmp);
      return tmp;
    }
    default: {
      throw CodegenError(expr->source_location,
                         "Expression {} is not an addressable space",
                         expr->expr_kind);
    }
  }
}

auto CodegenVisitor::emit_slice_field(SourceLocation* source_location,
                                      SliceType* slice_type,
                                      llvm::Value* alloca, SliceField field)
    -> llvm::Value* {
  switch (field) {
    case SliceField::Ptr: {
      auto ptr_type = llvm::PointerType::getUnqual(*llvm_context);
      auto gep = llvm_builder->CreateStructGEP(
          get_llvm_type(*source_location, slice_type), alloca, 0);

      return llvm_builder->CreateLoad(ptr_type, gep, "slice.ptr");
    }
    case SliceField::Length: {
      auto gep = llvm_builder->CreateStructGEP(
          get_llvm_type(*source_location, slice_type), alloca, 1);

      return llvm_builder->CreateLoad(llvm::Type::getInt64Ty(*llvm_context),
                                      gep, "slice.len");
    }
  }
}

auto CodegenVisitor::get_slice_field(SliceType* slice_type,
                                     Expression* place_expr, SliceField field)
    -> llvm::Value* {
  auto place_addr = emit_address(place_expr);
  return emit_slice_field(&place_expr->source_location, slice_type, place_addr,
                          field);
}

void CodegenVisitor::emit_bounds_check(SliceType* slice_type,
                                       Expression* place_expr,
                                       llvm::Value* index, llvm::Value* len,
                                       bool slice_end) {
  llvm::Value* end_index = len;
  if (slice_end) {
    end_index = llvm_builder->CreateAdd(len, llvm_builder->getInt64(1));
  }

  auto cond = llvm_builder->CreateICmpULT(index, end_index, "ult.tmp");
  auto if_inside = llvm::BasicBlock::Create(*llvm_context, "bounds.inside",
                                            current_function);

  auto if_outside = llvm::BasicBlock::Create(*llvm_context, "bounds.outside",
                                             current_function);

  llvm_builder->CreateCondBr(cond, if_inside, if_outside);
  llvm_builder->SetInsertPoint(if_outside);

  auto fmt = llvm_builder->CreateGlobalStringPtr(
      "Abort: Attemped to access array outside bounds. Index: %lli, array "
      "length: %lli\n",
      "abort.fmt");

  auto* dprintf_fn = llvm_module->getFunction("dprintf");
  auto* abort_fn = llvm_module->getFunction("abort");

  llvm_builder->CreateCall(dprintf_fn->getFunctionType(), dprintf_fn,
                           {llvm_builder->getInt32(2), fmt, index, len});
  llvm_builder->CreateCall(abort_fn->getFunctionType(), abort_fn, {});
  llvm_builder->CreateUnreachable();

  llvm_builder->SetInsertPoint(if_inside);
}

auto CodegenVisitor::emit_index_address(Type* place_type,
                                        Expression* place_expr,
                                        llvm::Value* index) -> llvm::Value* {
  llvm::Value* place{};

  switch (place_type->kind()) {
    case TypeKind::Array: {
      place = emit_address(place_expr);

      return llvm_builder->CreateInBoundsGEP(
          get_llvm_type(place_expr->source_location, place_type), place,
          {llvm_builder->getInt64(0), index});
    }
    case TypeKind::Slice: {
      auto slice_type = cast<SliceType>(place_type);
      place = get_slice_field(slice_type, place_expr, SliceField::Ptr);
      auto len = get_slice_field(slice_type, place_expr, SliceField::Length);
      emit_bounds_check(slice_type, place_expr, index, len);

      return llvm_builder->CreateGEP(
          get_llvm_type(place_expr->source_location, slice_type->base), place,
          {index});
    }
    default:
      throw CodegenError(place_expr->source_location,
                         "Forgot to handle this case. Type: {}",
                         place_type->kind());
  }
}

auto CodegenVisitor::emit_value(IndexExpr* access) -> llvm::Value* {
  auto index = emit_value(access->index_value.get());
  auto addr =
      emit_index_address(access->place_type, access->place_expr.get(), index);
  return llvm_builder->CreateLoad(
      get_llvm_type(access->source_location, access->resolved_type), addr);
}

auto CodegenVisitor::emit_value(DotAccessExpr* access) -> llvm::Value* {
  if (access->identifier == "length" &&
      (access->place_type->kind() == TypeKind::Array ||
       access->place_type->kind() == TypeKind::Slice)) {
    if (access->place_type->kind() == TypeKind::Array) {
      auto array_type = cast<ArrayType>(access->place_type);
      return llvm_builder->getInt64(array_type->size);
    } else {
      auto slice = cast<SliceType>(access->place_type);
      auto place_addr = emit_address(access->place_expr.get());
      auto gep = llvm_builder->CreateStructGEP(
          get_llvm_type(access->source_location, slice), place_addr, 1);
      return llvm_builder->CreateLoad(llvm::Type::getInt64Ty(*llvm_context),
                                      gep);
    }
  } else {
    throw CodegenError(access->source_location,
                       "Only array.length is implemented so far");
  }
}

bool is_aggregate_type(Type* type) {
  switch (type->kind()) {
    case TypeKind::Array:
    case TypeKind::Slice:
      return true;
    default:
      return false;
  }
}

void CodegenVisitor::emit_and_store(Type* value_type, Expression* expr,
                                    llvm::Value* destination) {
  if (is_aggregate_type(value_type)) {
    emit_aggregate(expr, destination);
  } else {
    auto value = emit_value(expr);
    llvm_builder->CreateStore(value, destination);
  }
}

void CodegenVisitor::emit_aggregate(ArrayLiteralExpr* node,
                                    llvm::Value* destination) {
  for (size_t index = 0; index < node->elements.size(); index++) {
    auto& element = node->elements.at(index);
    auto llvm_index =
        llvm::ConstantInt::get(llvm::Type::getInt64Ty(*llvm_context), index);

    auto gep = llvm_builder->CreateInBoundsGEP(
        get_llvm_type(node->source_location, node->array_type), destination,
        {llvm_builder->getInt64(0), llvm_index});

    emit_and_store(node->element_type, element.get(), gep);
  }
}

void CodegenVisitor::emit_aggregate(AddressOfExpr* node,
                                    llvm::Value* destination) {
  if (node->resolved_type->kind() != TypeKind::Slice) {
    throw CodegenError(
        node->source_location,
        "Attempt to emit aggregate codegen on non-aggregate type: {}",
        node->resolved_type->kind());
  }

  if (node->place_type->kind() != TypeKind::Array) {
    throw CodegenError(node->source_location,
                       "Attempt to emit slice aggregate by using address "
                       "operator on non-aggregate type {}",
                       node->place_type->kind());
  }

  auto value_addr = emit_address(node->place_expr.get());
  auto llvm_type = get_llvm_type(node->source_location, node->resolved_type);
  auto array_type = cast<ArrayType>(node->place_type);

  auto ptr = llvm_builder->CreateStructGEP(llvm_type, destination, 0);
  auto len = llvm_builder->CreateStructGEP(llvm_type, destination, 1);

  llvm_builder->CreateStore(value_addr, ptr);
  llvm_builder->CreateStore(llvm_builder->getInt64(array_type->size), len);
}

void CodegenVisitor::emit_aggregate(VariableExpr* node,
                                    llvm::Value* destination) {
  auto var_alloca = emit_address(node);
  auto type = get_llvm_type(node->source_location, node->resolved_type);
  auto& data_layout = llvm_module->getDataLayout();
  auto alignment = data_layout.getABITypeAlign(type);
  auto size = data_layout.getTypeAllocSize(type);

  llvm_builder->CreateMemCpy(destination, alignment, var_alloca, alignment,
                             size);
}

void CodegenVisitor::emit_aggregate(SliceExpr* node, llvm::Value* destination) {
  auto llvm_type = get_llvm_type(node->source_location, node->resolved_type);

  auto start = node->start_expr ? emit_value(node->start_expr.get())
                                : llvm_builder->getInt64(0);
  llvm::Value* end{};

  // get the start pointer
  auto start_ptr =
      emit_index_address(node->place_type, node->place_expr.get(), start);

  // slices are bounds checked at runtime. Array ranges are already checked.
  if (node->place_type->kind() == TypeKind::Slice) {
    auto slice_type = cast<SliceType>(node->place_type);
    auto place_expr = node->place_expr.get();
    auto len = get_slice_field(slice_type, place_expr, SliceField::Length);

    end = node->end_expr ? emit_value(node->end_expr.get()) : len;
    emit_bounds_check(slice_type, place_expr, end, len, true);
  } else if (node->place_type->kind() == TypeKind::Array) {
    auto array_type = cast<ArrayType>(node->place_type);

    end = node->end_expr ? emit_value(node->end_expr.get())
                         : llvm_builder->getInt64(array_type->size);
  } else {
    throw CodegenError(node->source_location,
                       "Shouldn't emit slice expression on non-indexable type");
  }

  auto slice_length = llvm_builder->CreateSub(end, start, "slice.length");

  auto ptr = llvm_builder->CreateStructGEP(llvm_type, destination, 0);
  auto len = llvm_builder->CreateStructGEP(llvm_type, destination, 1);
  llvm_builder->CreateStore(start_ptr, ptr);
  llvm_builder->CreateStore(slice_length, len);
}

void CodegenVisitor::emit_aggregate(StringLiteralExpr* node,
                                    llvm::Value* destination) {
  if (!node->value.empty() && node->value.back() == '\0') {
    node->value.remove_suffix(1);
  }

  llvm::StringRef str_ref{node->value.data(), node->value.size()};
  auto* str_const =
      llvm::ConstantDataArray::getString(*llvm_context, str_ref, false);

  auto* str = new llvm::GlobalVariable(*llvm_module, str_const->getType(), true,
                                       llvm::GlobalValue::PrivateLinkage,
                                       str_const, "string.literal");
  // auto str = llvm_builder->CreateGlobalString(str_ref, "string.literal");
  switch (node->resolved_type->kind()) {
    case TypeKind::Array: {
      // Write string bytes into the destination
      auto type = get_llvm_type(node->source_location, node->resolved_type);
      auto& data_layout = llvm_module->getDataLayout();
      auto alignment = data_layout.getABITypeAlign(type);
      auto size = data_layout.getTypeAllocSize(type);

      llvm_builder->CreateMemCpy(destination, alignment, str, alignment, size);
      break;
    }

    case TypeKind::Slice: {
      // Write a slice into the destination
      auto llvm_type =
          get_llvm_type(node->source_location, node->resolved_type);
      auto ptr = llvm_builder->CreateStructGEP(llvm_type, destination, 0);
      auto len = llvm_builder->CreateStructGEP(llvm_type, destination, 1);
      llvm_builder->CreateStore(str, ptr);
      llvm_builder->CreateStore(llvm_builder->getInt64(node->value.size()),
                                len);
      break;
    }
    default: {
      throw CodegenError(node->source_location,
                         "Can't assign string literal to type {}",
                         node->resolved_type->kind());
      break;
    }
  }
}

void CodegenVisitor::emit_aggregate(Expression* expr,
                                    llvm::Value* destination) {
  switch (expr->expr_kind) {
    case ExpressionKind::ArrayLiteral:
      emit_aggregate(cast_expr<ArrayLiteralExpr>(expr), destination);
      break;
    case ExpressionKind::AddressOf:
      emit_aggregate(cast_expr<AddressOfExpr>(expr), destination);
      break;
    case ExpressionKind::Variable:
      emit_aggregate(cast_expr<VariableExpr>(expr), destination);
      break;
    case ExpressionKind::Slice:
      emit_aggregate(cast_expr<SliceExpr>(expr), destination);
      break;
    case ExpressionKind::StringLiteral:
      emit_aggregate(cast_expr<StringLiteralExpr>(expr), destination);
      break;
    default:
      throw CodegenError(expr->source_location,
                         "Attempt to emit aggregate from node of kind {}",
                         expr->expr_kind);
  }
}

/// Creates an alloca in the entry block of the current function
auto CodegenVisitor::create_alloca(llvm::Type* type, llvm::Value* array_size,
                                   const llvm::Twine& name)
    -> llvm::AllocaInst* {
  llvm::IRBuilder<> temp_builder(&current_function->getEntryBlock(),
                                 current_function->getEntryBlock().begin());

  return temp_builder.CreateAlloca(type, array_size, name);
}

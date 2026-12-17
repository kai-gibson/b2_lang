#include "codegen/code_generation_visitor.h"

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

  llvm::Function::Create(printf_type, llvm::Function::ExternalLinkage, "printf",
                         *llvm_module);
}

auto CodegenVisitor::emit(ASTNode& expr) -> llvm::Value* {
  expr.accept(*this);
  return result;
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

void CodegenVisitor::store_slice_from_array(llvm::Value* slice_alloca,
                                            SliceType* slice_type,
                                            uint64_t size, ASTNode& value) {
  auto value_addr = emit(value);
  auto llvm_type = get_llvm_type(value.source_location, slice_type);

  auto ptr = llvm_builder->CreateStructGEP(llvm_type, slice_alloca, 0);
  auto len = llvm_builder->CreateStructGEP(llvm_type, slice_alloca, 1);

  llvm_builder->CreateStore(value_addr, ptr);
  llvm_builder->CreateStore(llvm_builder->getInt64(size), len);
}

void CodegenVisitor::visit(VariableDeclarationStatement& stmt) {
  auto* exists = named_values[stmt.name];
  if (exists) {
    throw CodegenError(
        stmt.source_location,
        "Cannot declare same variable twice; use `set x = 1` to modify "
        "value");
  }

  if (!stmt.declaration_type) {
    throw CodegenError(stmt.source_location, "Unable to resolve variable type");
  }

  auto type = get_llvm_type(stmt.source_location, stmt.declaration_type);
  auto* alloca = create_alloca(type, nullptr, stmt.name);
  named_values[stmt.name] = alloca;

  emit_and_store(stmt.declaration_type, stmt.value.get(), alloca);
  return;
}

void CodegenVisitor::visit(VariableAssignmentStatement& stmt) {
  auto place_expr = emit_address(stmt.place_expr.get());
  // Array literals need to turn into N getelementptr + CreateStore calls
  if (stmt.value_expr->kind() == NodeKind::ArrayLiteralExpression) {
    auto arr = cast<ArrayLiteralExpression>(stmt.value_expr.get());
    emit_array_stores(place_expr, *arr);

    return;
  }

  emit_and_store(stmt.assignment_type, stmt.value_expr.get(), place_expr);
  return;
}

void CodegenVisitor::visit(BinaryExpression& expr) {
  auto l = emit(*expr.lhs);
  auto r = emit(*expr.rhs);

  if (!l || !r) {
    throw CodegenError(expr.source_location,
                       "codegen failed on BinaryExpression");
  }

  if (!expr.resolved_type) {
    throw CodegenError(expr.source_location,
                       "Couldn't resolve type for binary expression");
  }

  if (expr.resolved_type->kind() == TypeKind::Bool) {
    if (!expr.operand_type) {
      throw CodegenError(expr.source_location,
                         "Couldn't resolve type for boolean expression");
    }
  }

  result = emit_binary(*llvm_builder, expr, l, r);
}

void CodegenVisitor::visit(FloatLiteralExpression& expr) {
  if (expr.resolved_type->kind() == TypeKind::Float64) {
    result = llvm::ConstantFP::get(*llvm_context, llvm::APFloat(expr.value));
  } else {
    result = llvm::ConstantFP::get(
        *llvm_context, llvm::APFloat(static_cast<float>(expr.value)));
  }
}

void CodegenVisitor::visit(IntLiteralExpression& expr) {
  if (is_float(expr.resolved_type)) {
    switch (expr.resolved_type->kind()) {
      case TypeKind::Float32: {
        result = llvm::ConstantFP::get(
            *llvm_context, llvm::APFloat(expr.value.convert_to<float>()));
        return;
      }
      case TypeKind::Float64: {
        result = llvm::ConstantFP::get(
            *llvm_context, llvm::APFloat(expr.value.convert_to<double>()));
        return;
      }
      default:
        throw CodegenError(expr.source_location, "is_float is busted");
    }
  }

  int32_t num_bits{};
  switch (expr.resolved_type->kind()) {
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
      throw CodegenError(expr.source_location,
                         "Got a non integer type inside int literal codegen.");
  }

  bool is_signed{};
  switch (expr.resolved_type->kind()) {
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
      throw CodegenError(expr.source_location,
                         "Got a non integer type inside int literal codegen.");
  }

  result = llvm::ConstantInt::get(
      *llvm_context,
      llvm::APInt(num_bits, expr.value.convert_to<uint64_t>(), is_signed));
}

void CodegenVisitor::visit(VariableExpression& expr) {
  auto* alloca = named_values[expr.name];
  if (!alloca) {
    throw CodegenError(expr.source_location, "Unknown variable name: {}",
                       expr.name);
  }

  if (!expr.resolved_type) {
    throw CodegenError(expr.source_location,
                       "Unable to resolve variable expression type");
  }

  auto type = get_llvm_type(expr.source_location, expr.resolved_type);

  result = llvm_builder->CreateLoad(type, alloca, expr.name);
}

void CodegenVisitor::visit(Program& expr) {
  for (auto& func : expr.functions) {
    result = emit(*func);
  }
}

void CodegenVisitor::visit(ShowStatement& stmt) {
  llvm::Constant* fmt;
  switch (stmt.expr_type->kind()) {
    case TypeKind::Int8:
      fmt = llvm_builder->CreateGlobalStringPtr("%hhd\n", "fmt");
      break;
    case TypeKind::UInt8:
      fmt = llvm_builder->CreateGlobalStringPtr("%hhi\n", "fmt");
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
      throw CodegenError(stmt.source_location,
                         "Show isn't implemented for type: {}",
                         stmt.expr_type->kind());
  }

  auto* printf_fn = llvm_module->getFunction("printf");

  result = emit(*stmt.expr);
  result = llvm_builder->CreateCall(printf_fn->getFunctionType(), printf_fn,
                                    {fmt, result});
}

void CodegenVisitor::visit(FunctionDeclaration& func_declaration) {
  named_values.clear();

  if (func_declaration.resolved_type->return_type == nullptr) {
    throw CodegenError(func_declaration.source_location,
                       "Return type not resolved for function {}",
                       func_declaration.name);
  }

  // build vec of param types - don't emit them yet
  std::vector<llvm::Type*> params;
  for (auto& p : func_declaration.parameters) {
    auto param = cast<FunctionParameterStatement>(p.get());
    params.push_back(get_llvm_type(param->source_location, param->type));
  }

  auto func_type = llvm::FunctionType::get(
      get_llvm_type(func_declaration.source_location,
                    func_declaration.resolved_type->return_type),
      params, false);

  auto* func =
      llvm::Function::Create(func_type, llvm::Function::ExternalLinkage,
                             func_declaration.name, *llvm_module);

  this->current_function = func;
  auto* entry = llvm::BasicBlock::Create(*llvm_context, "entry", func);
  llvm_builder->SetInsertPoint(entry);

  // produce llvm::Value's for each argument and store them in the named_values
  for (size_t index = 0; index < func->arg_size(); index++) {
    auto param = cast<FunctionParameterStatement>(
        func_declaration.parameters.at(index).get());

    auto arg = func->getArg(index);
    arg->setName(param->name);

    auto alloca = create_alloca(arg->getType(), nullptr, param->name + ".addr");
    llvm_builder->CreateStore(arg, alloca);

    this->named_values[param->name] = alloca;
  }

  result = emit(*func_declaration.statements);
  auto return_type = func_declaration.resolved_type->return_type;

  // if a unit func has no return, add one
  if (return_type == context->type_interner.get_unit()) {
    if (llvm_builder->GetInsertBlock() != nullptr &&
        llvm_builder->GetInsertBlock()->getTerminator() == nullptr) {
      llvm_builder->CreateRetVoid();
    }
  }
}

void CodegenVisitor::visit(ReturnStatement& ret) {
  if (ret.expr != nullptr) {
    auto value = emit(*ret.expr);

    result = llvm_builder->CreateRet(value);
  } else {
    result = llvm_builder->CreateRetVoid();
  }
}

void CodegenVisitor::visit(TypeExpression& ret) { (void)ret; }
void CodegenVisitor::visit(PointerTypeExpression& ret) { (void)ret; }
void CodegenVisitor::visit(ArrayTypeExpression& arr) { (void)arr; }
void CodegenVisitor::visit(SliceTypeExpression& slice) { (void)slice; }

void CodegenVisitor::visit(FunctionCall& funccall) {
  auto* fn = llvm_module->getFunction(funccall.name);
  if (!fn) {
    throw CodegenError(funccall.source_location, "Function {} does not exist",
                       funccall.name);
  }

  std::vector<llvm::Value*> args;
  args.reserve(funccall.arguments.size());

  for (const auto& arg : funccall.arguments) {
    llvm::Value* value = nullptr;

    // aggregates need a temporary allocated
    if (is_aggregate_type(arg.type)) {
      auto llvm_type = get_llvm_type(arg.argument->source_location, arg.type);
      auto tmp = create_alloca(llvm_type, nullptr, "agg.tmp");

      emit_aggregate(arg.argument.get(), tmp);
      value = llvm_builder->CreateLoad(llvm_type, tmp);
    } else {
      value = emit(*arg.argument);
    }

    args.push_back(value);
  }

  result = llvm_builder->CreateCall(fn->getFunctionType(), fn, args);
}

void CodegenVisitor::visit(IfStatement& if_stmt) {
  auto cond = emit(*if_stmt.condition);

  if (if_stmt.if_else) {
    auto* if_then =
        llvm::BasicBlock::Create(*llvm_context, "if.then", current_function);

    auto* if_else =
        llvm::BasicBlock::Create(*llvm_context, "if.else", current_function);

    auto* if_end =
        llvm::BasicBlock::Create(*llvm_context, "if.end", current_function);

    llvm_builder->CreateCondBr(cond, if_then, if_else);
    llvm_builder->SetInsertPoint(if_then);

    auto if_then_val = emit(*if_stmt.if_then);

    llvm_builder->SetInsertPoint(if_else);
    emit(*if_stmt.if_else);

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

    result = if_then_val;
  } else {
    auto* if_then =
        llvm::BasicBlock::Create(*llvm_context, "if.then", current_function);

    auto* if_end =
        llvm::BasicBlock::Create(*llvm_context, "if.end", current_function);

    llvm_builder->CreateCondBr(cond, if_then, if_end);
    llvm_builder->SetInsertPoint(if_then);

    auto if_then_val = emit(*if_stmt.if_then);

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

    result = if_then_val;
  }
}

void CodegenVisitor::visit(BlockStatement& block) {
  for (const auto& stmt : block.statements) {
    if (llvm_builder->GetInsertBlock() != nullptr) {
      result = emit(*stmt);
    }
  }
}

void CodegenVisitor::visit(LoopStatement& loop) {
  auto loop_body =
      llvm::BasicBlock::Create(*llvm_context, "loop.body", current_function);
  auto loop_end =
      llvm::BasicBlock::Create(*llvm_context, "loop.end", current_function);
  loop_block_stack.push(LoopBlocks{.body = loop_body, .end = loop_end});

  llvm_builder->CreateBr(loop_body);
  llvm_builder->SetInsertPoint(loop_body);

  loop.body->accept(*this);

  // reset to start of loop body
  llvm_builder->CreateBr(loop_body);

  llvm_builder->SetInsertPoint(loop_end);

  loop_block_stack.pop();
}

void CodegenVisitor::visit(BreakStatement& brk) {
  auto current_loop_block = loop_block_stack.back();
  if (!current_loop_block.has_value()) {
    throw CodegenError(brk.source_location, "Break codegen hit without loop");
  }
  llvm_builder->CreateBr(current_loop_block->end);
}

void CodegenVisitor::visit(CycleStatement& cycle) {
  auto current_loop_block = loop_block_stack.back();
  if (!current_loop_block.has_value()) {
    throw CodegenError(cycle.source_location, "Cycle codegen hit without loop");
  }
  llvm_builder->CreateBr(current_loop_block->body);
}

void CodegenVisitor::visit(UnaryExpression& unary_expr) {
  auto operand = emit(*unary_expr.operand);

  result = emit_unary(*llvm_builder, unary_expr, operand);
}

void CodegenVisitor::visit(AddressOfExpression& addr) {
  result = emit_address(addr.place_expr.get());
}

void CodegenVisitor::visit(DereferenceExpression& deref) {
  auto type = get_llvm_type(deref.source_location, deref.resolved_type);
  result = llvm_builder->CreateLoad(type, emit_address(&deref));
}

void CodegenVisitor::visit(ArrayLiteralExpression& array) {
  throw std::runtime_error("Not implemented");
}

void CodegenVisitor::visit(FunctionParameterStatement& param) {
  auto* exists = named_values[param.name];
  if (exists) {
    throw CodegenError(
        param.source_location,
        "Cannot declare same variable twice; use `set x = 1` to modify "
        "value");
  }

  if (!param.type) {
    throw CodegenError(param.source_location,
                       "Unable to resolve parameter type");
  }

  auto type = get_llvm_type(param.source_location, param.type);
  auto* alloca = create_alloca(type, nullptr, param.name);

  named_values[param.name] = alloca;
  result = alloca;
  return;
}

auto CodegenVisitor::emit_address(ASTNode* node) -> llvm::Value* {
  switch (node->kind()) {
    case NodeKind::DereferenceExpression: {
      auto expr = cast<DereferenceExpression>(node);
      return emit(*expr->pointer);
    }
    case NodeKind::VariableExpression: {
      auto expr = cast<VariableExpression>(node);
      auto* alloca = named_values[expr->name];
      if (!alloca) {
        throw CodegenError(expr->source_location, "Unknown variable name: {}",
                           expr->name);
      }
      return alloca;
    }
    case NodeKind::ArrayAccessExpression: {
      return emit_array_access_address(cast<ArrayAccessExpression>(node));
    }
    default:
      throw CodegenError(node->source_location,
                         "Expression is not an addressable space");
  }
}

void CodegenVisitor::emit_array_stores(llvm::Value* target,
                                       ArrayLiteralExpression& array) {
  // expand array literals into multiple stores plus getelementptr's
  for (size_t index = 0; index < array.elements.size(); index++) {
    auto& element = array.elements.at(index);
    auto llvm_index =
        llvm::ConstantInt::get(llvm::Type::getInt64Ty(*llvm_context), index);

    auto gep = llvm_builder->CreateInBoundsGEP(
        get_llvm_type(array.source_location, array.array_type), target,
        {llvm_builder->getInt64(0), llvm_index});

    if (element->kind() == NodeKind::ArrayLiteralExpression) {
      auto nested_array = cast<ArrayLiteralExpression>(element.get());
      emit_array_stores(gep, *nested_array);
    } else {
      auto value = emit(*element);
      llvm_builder->CreateStore(value, gep);
    }
  }
}

auto CodegenVisitor::emit_array_access_address(ArrayAccessExpression* access)
    -> llvm::Value* {
  auto place = emit_address(access->place_expr.get());
  auto index = emit(*access->index_value);

  return llvm_builder->CreateInBoundsGEP(
      get_llvm_type(access->source_location, access->array_type), place,
      {llvm_builder->getInt64(0), index});
}

void CodegenVisitor::visit(ArrayAccessExpression& access) {
  auto addr = emit_array_access_address(&access);
  result = llvm_builder->CreateLoad(
      get_llvm_type(access.source_location, access.resolved_type), addr);
}

void CodegenVisitor::visit(DotAccessExpression& access) {
  if (access.identifier == "length" &&
      (access.place_type->kind() == TypeKind::Array ||
       access.place_type->kind() == TypeKind::Slice)) {
    if (access.place_type->kind() == TypeKind::Array) {
      auto array_type = cast<ArrayType>(access.place_type);
      result = llvm_builder->getInt64(array_type->size);
      return;
    } else {
      auto slice = cast<SliceType>(access.place_type);
      auto place_addr = emit_address(access.place_expr.get());
      auto gep = llvm_builder->CreateStructGEP(
          get_llvm_type(access.source_location, slice), place_addr, 1);
      result =
          llvm_builder->CreateLoad(llvm::Type::getInt64Ty(*llvm_context), gep);
      return;
    }
  } else {
    throw CodegenError(access.source_location,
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

void CodegenVisitor::emit_and_store(Type* value_type, ASTNode* node,
                                    llvm::Value* destination) {
  if (is_aggregate_type(value_type)) {
    emit_aggregate(node, destination);
  } else {
    auto value = emit(*node);
    llvm_builder->CreateStore(value, destination);
  }
}

void CodegenVisitor::emit_aggregate(ArrayLiteralExpression* node,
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

void CodegenVisitor::emit_aggregate(AddressOfExpression* node,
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

void CodegenVisitor::emit_aggregate(VariableExpression* node,
                                    llvm::Value* destination) {
  auto var_alloca = emit_address(node);
  auto type = get_llvm_type(node->source_location, node->resolved_type);
  auto& data_layout = llvm_module->getDataLayout();
  auto alignment = data_layout.getABITypeAlign(type);
  auto size = data_layout.getTypeAllocSize(type);

  llvm_builder->CreateMemCpy(destination, alignment, var_alloca, alignment,
                             size);
}

void CodegenVisitor::emit_aggregate(ASTNode* node, llvm::Value* destination) {
  switch (node->kind()) {
    case NodeKind::ArrayLiteralExpression:
      emit_aggregate(cast<ArrayLiteralExpression>(node), destination);
      break;
    case NodeKind::AddressOfExpression:
      emit_aggregate(cast<AddressOfExpression>(node), destination);
      break;
    case NodeKind::VariableExpression:
      emit_aggregate(cast<VariableExpression>(node), destination);
      break;
    default:
      throw CodegenError(node->source_location,
                         "Attempt to emit aggregate from node of kind {}",
                         node->kind());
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

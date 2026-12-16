#include "type_check_visitor.h"

#include <utility>

#include "ast.h"
#include "compile_error.h"
#include "types.h"

auto is_literal(const Type* type) -> bool {
  switch (type->kind()) {
    case TypeKind::IntLiteral:
    case TypeKind::FloatLiteral:
      return true;
    default:
      return false;
  }
}

auto is_integer(const Type* type) -> bool {
  switch (type->kind()) {
    case TypeKind::Int8:
    case TypeKind::Int16:
    case TypeKind::Int32:
    case TypeKind::Int64:
    case TypeKind::UInt8:
    case TypeKind::UInt16:
    case TypeKind::UInt32:
    case TypeKind::UInt64:
      return true;
    default:
      return false;
  }
}

auto int_is_in_range(bmp::int128_t& value, Type* expected) -> bool {
  switch (expected->kind()) {
    case TypeKind::Int8:
      return value >= INT8_MIN && value <= INT8_MAX;
    case TypeKind::Int16:
      return value >= INT16_MIN && value <= INT16_MAX;
    case TypeKind::Int32:
      return value >= INT32_MIN && value <= INT32_MAX;
    case TypeKind::Int64:
      return value >= INT64_MIN && value <= INT64_MAX;
    case TypeKind::UInt8:
      return value >= 0 && value <= UINT8_MAX;
    case TypeKind::UInt16:
      return value >= 0 && value <= UINT16_MAX;
    case TypeKind::UInt32:
      return value >= 0 && value <= UINT32_MAX;
    case TypeKind::UInt64:
      return value >= 0 && value <= UINT64_MAX;
    case TypeKind::Float32: {
      constexpr int64_t MAX_F32_VALUE = 1LL << 24;
      return value >= -MAX_F32_VALUE && value <= MAX_F32_VALUE;
    }
    case TypeKind::Float64: {
      constexpr int64_t MAX_F64_VALUE = 1LL << 53;
      return value >= -MAX_F64_VALUE && value <= MAX_F64_VALUE;
    }
    default:
      return false;
  }
}

auto float_is_in_range(double value, Type* expected) -> bool {
  switch (expected->kind()) {
    case TypeKind::Float32: {
      constexpr auto MAX_F32_VALUE = static_cast<double>(1LL << 24);
      return value >= -MAX_F32_VALUE && value <= MAX_F32_VALUE;
    }
    case TypeKind::Float64: {
      constexpr auto MAX_F64_VALUE = static_cast<double>(1LL << 53);
      return value >= -MAX_F64_VALUE && value <= MAX_F64_VALUE;
    }
    default:
      return false;
  }
}

auto get_literal_default(Type* type, SourceLocation loc, Context* context)
    -> Type* {
  switch (type->kind()) {
    case TypeKind::IntLiteral:
      return context->type_interner.get_int32();
    case TypeKind::FloatLiteral:
      return context->type_interner.get_float64();
    default:
      throw TypeError(
          loc, "Can't give a default literal value for non-literal type \"{}\"",
          type->kind());
  }
}

auto verify_place_expr(ASTNode* node, std::string_view message) -> void {
  switch (node->kind()) {
    case NodeKind::VariableExpression:
    case NodeKind::DereferenceExpression:
    case NodeKind::ArrayAccessExpression:
      return;
    default:
      throw TypeError(node->source_location, "{} value expression: {}", message,
                      node->kind());
  }
}

VariableScopeStack::VariableScopeStack() { _scope_map.emplace_back(); }

auto VariableScopeStack::find(const std::string& key) -> Type* {
  for (auto& scope : _scope_map) {
    auto it = scope.find(key);
    if (it != scope.end()) return it->second;
  }

  return nullptr;
}

auto VariableScopeStack::push() -> void { _scope_map.emplace_back(); }
auto VariableScopeStack::pop() -> void { _scope_map.pop_back(); }
auto VariableScopeStack::store(const std::string& key, Type* value) -> void {
  _scope_map.back()[key] = value;
}

auto TypeCheckVisitor::infer_expr_top_level(ASTNode* node) -> Type* {
  auto resolved_type = infer_expr(node);

  // if it's a literal, we need to default it and push the type back down
  if (is_literal(resolved_type)) {
    resolved_type = get_literal_default(resolved_type, node->source_location,
                                        this->context);
    check_expr(node, resolved_type);
  }

  return resolved_type;
}

void TypeCheckVisitor::visit_statement_var_decl(
    VariableDeclarationStatement* decl) {
  auto found = variable_scope_stack.find(decl->name);

  if (found) {
    throw TypeError(decl->source_location,
                    "Attempted re-declaration of variable \"{}\"", decl->name);
  }

  // if there's a type annotation, drill it down into the value
  if (decl->type_identifier) {
    decl->declaration_type = infer_expr(decl->type_identifier.get());

    check_expr(decl->value.get(), decl->declaration_type);
  } else {
    // otherwise infer it
    decl->declaration_type = infer_expr_top_level(decl->value.get());
  }

  variable_scope_stack.store(decl->name, decl->declaration_type);
}

void TypeCheckVisitor::visit_statement_if(IfStatement* ifstmt) {
  Type* expected = context->type_interner.get_bool();

  check_expr(ifstmt->condition.get(), expected);

  visit_statement_node(ifstmt->if_then.get());

  if (ifstmt->if_else) {
    visit_statement_node(ifstmt->if_else.get());
  }
}

auto TypeCheckVisitor::block_statement(
    std::vector<std::unique_ptr<ASTNode>>& statements) -> void {
  for (const auto& stmt : statements) {
    visit_statement_node(stmt.get());
  }
}

void TypeCheckVisitor::visit_statement_block_stmt(BlockStatement* block) {
  variable_scope_stack.push();

  block_statement(block->statements);

  variable_scope_stack.pop();
}

void TypeCheckVisitor::visit_statement_var_assign(
    VariableAssignmentStatement* var) {
  verify_place_expr(var->place_expr.get(), "Cannot assign to");
  auto type_place_expr = infer_expr(var->place_expr.get());
  var->assignment_type = type_place_expr;

  check_expr(var->value_expr.get(), type_place_expr);
}

void TypeCheckVisitor::visit_statement_program(Program* prog) {
  for (auto& fn : prog->functions) {
    visit_statement_node(fn.get());
  }
}

void TypeCheckVisitor::visit_statement_fn_decl(FunctionDeclaration* fn) {
  this->current_function = fn;
  // annotate the params
  for (auto& param : fn->parameters) {
    visit_statement_node(param.get());
  }

  Type* return_type{};
  if (fn->return_type) {
    return_type = infer_expr(fn->return_type.get());
  } else {
    // default to unit with no annotation
    return_type = context->type_interner.get_unit();
  }

  // build function type
  auto param_span = context->allocate_span<Type*>(fn->parameters.size());

  for (size_t index = 0; index < fn->parameters.size(); index++) {
    auto param =
        cast<FunctionParameterStatement>(fn->parameters.at(index).get());
    param_span[index] = param->type;
  }

  fn->resolved_type =
      context->type_interner.get_function(return_type, param_span);

  variable_scope_stack.push();

  // inject func params into scope
  for (const auto& param : fn->parameters) {
    auto func_param = cast<FunctionParameterStatement>(param.get());
    variable_scope_stack.store(func_param->name, func_param->type);
  }

  auto statements = cast<BlockStatement>(fn->statements.get());
  block_statement(statements->statements);

  variable_scope_stack.pop();

  function_map[fn->name] = fn->resolved_type;
}

void TypeCheckVisitor::visit_statement_show(ShowStatement* show) {
  show->expr_type = infer_expr_top_level(show->expr.get());
}

void TypeCheckVisitor::visit_statement_return(ReturnStatement* ret) {
  if (current_function == nullptr)
    throw std::runtime_error("Current function is nullptr!");

  if (current_function->resolved_type->return_type !=
      context->type_interner.get_unit()) {
    check_expr(ret->expr.get(), current_function->resolved_type->return_type);
  }

  ret->expr_type = current_function->resolved_type->return_type;
}

/// Recursive visitor for statements. This is not for expressions.
void TypeCheckVisitor::visit_statement_node(ASTNode* node) {
  switch (node->kind()) {
    case NodeKind::FunctionDeclaration:
      visit_statement_fn_decl(cast<FunctionDeclaration>(node));
      break;
    case NodeKind::Program:
      visit_statement_program(cast<Program>(node));
      break;
    case NodeKind::VariableAssignmentStatement:
      visit_statement_var_assign(cast<VariableAssignmentStatement>(node));
      break;
    case NodeKind::VariableDeclarationStatement:
      visit_statement_var_decl(cast<VariableDeclarationStatement>(node));
      break;
    case NodeKind::ShowStatement:
      visit_statement_show(cast<ShowStatement>(node));
      break;
    case NodeKind::ReturnStatement:
      visit_statement_return(cast<ReturnStatement>(node));
      break;
    case NodeKind::IfStatement:
      visit_statement_if(cast<IfStatement>(node));
      break;
    case NodeKind::BlockStatement:
      visit_statement_block_stmt(cast<BlockStatement>(node));
      break;
    case NodeKind::LoopStatement:
      visit_statement_loop(cast<LoopStatement>(node));
      break;
    case NodeKind::BreakStatement:
      visit_statement_break(cast<BreakStatement>(node));
      break;
    case NodeKind::CycleStatement:
      visit_statement_cycle(cast<CycleStatement>(node));
      break;
    case NodeKind::FunctionParameterStatement:
      visit_statement_param(cast<FunctionParameterStatement>(node));
      break;
    case NodeKind::FunctionCall: {
      check_expr_func_call(cast<FunctionCall>(node),
                           context->type_interner.get_unit());
      break;
    }
    case NodeKind::FloatLiteralExpression:
    case NodeKind::BinaryExpression:
    case NodeKind::VariableExpression:
    case NodeKind::TypeExpression:
    case NodeKind::PointerTypeExpression:
    case NodeKind::IntLiteralExpression:
    case NodeKind::UnaryExpression:
    case NodeKind::AddressOfExpression:
    case NodeKind::DereferenceExpression:
    case NodeKind::ArrayTypeExpression:
    case NodeKind::ArrayLiteralExpression:
    case NodeKind::ArrayAccessExpression:
    case NodeKind::DotAccessExpression:
    case NodeKind::SliceTypeExpression:
      throw TypeError(
          node->source_location,
          "visit_statement_node should never visit an expression node");
  }
}

void TypeCheckVisitor::check_expr_int_literal(IntLiteralExpression* node,
                                              Type* expected) {
  if (is_integer(expected) || is_float(expected)) {
    if (!int_is_in_range(node->value, expected)) {
      throw TypeError(
          node->source_location,
          "Integer literal ({}) cannot fit in type {} without data loss",
          node->value.str(), expected->kind());
    }

    node->resolved_type = expected;
  } else {
    throw TypeError(node->source_location,
                    "Cannot implicitly convert Integer literal ({}) to type {}",
                    node->value.str(), expected->kind());
  }
}

void TypeCheckVisitor::check_expr_type_expr(TypeExpression* node,
                                            Type* expected) {
  throw TypeError(node->source_location,
                  "Attempt to check Type expression {} against type {}",
                  node->name, expected->kind());
}

void TypeCheckVisitor::check_expr_pointer_type_expr(PointerTypeExpression* node,
                                                    Type* expected) {
  throw TypeError(node->source_location,
                  "Attempt to check PointerType expression against type {}",
                  expected->kind());
}

void TypeCheckVisitor::check_func_args(FunctionCall* call,
                                       FunctionType* target_func) {
  if (call->arguments.size() != target_func->parameters.size()) {
    throw TypeError(
        call->source_location,
        "Wrong number of parameters for function {}. Expected {}, got {}",
        call->name, target_func->parameters.size(), call->arguments.size());
  }

  for (size_t index = 0; index < target_func->parameters.size(); index++) {
    check_expr(call->arguments.at(index).argument.get(),
               target_func->parameters[index]);
    call->arguments.at(index).type = target_func->parameters[index];
  }
}

void TypeCheckVisitor::check_expr_func_call(FunctionCall* node,
                                            Type* expected) {
  auto it = function_map.find(node->name);
  if (it == function_map.end()) {
    throw TypeError(node->source_location, "Call to undefined function \"{}\"",
                    node->name);
  }

  auto target_func = cast<FunctionType>(it->second);

  if (target_func->return_type != expected) {
    throw TypeError(node->source_location,
                    "Expected {}, Got {} from call to function \"{}\"",
                    expected->kind(), target_func->return_type->kind(),
                    node->name);
  }

  check_func_args(node, target_func);
}

void TypeCheckVisitor::check_expr_var_expr(VariableExpression* node,
                                           Type* expected) {
  auto found = variable_scope_stack.find(node->name);
  if (found == nullptr) {
    throw TypeError(node->source_location, "Usage of undefined variable \"{}\"",
                    node->name);
  }

  if (found->kind() != expected->kind()) {
    throw TypeError(node->source_location,
                    "Expected type {}, got {} from usage of variable \"{}\"",
                    expected->kind(), found->kind(), node->name);
  }

  node->resolved_type = expected;
}

void TypeCheckVisitor::check_expr_bin_expr(BinaryExpression* node,
                                           Type* expected) {
  // bool operators have a different operand type to resolved type
  auto rule = binary_op_rule(node->op);

  if (rule.return_type == BinaryReturnType::Bool) {
    // bools get inferred since their resolved type isn't related to the operand
    // type
    infer_expr_bin_expr(node);
  } else {
    node->resolved_type = expected;
    node->operand_type = expected;

    if (!(rule.type_flags & expected->flags()).any()) {
      throw TypeError(node->source_location, "Operator {} invalid for type {}",
                      node->op, expected->kind());
    }

    check_expr(node->lhs.get(), expected);
    check_expr(node->rhs.get(), expected);
  }
}

void TypeCheckVisitor::check_expr_float_literal(FloatLiteralExpression* node,
                                                Type* expected) {
  if (!is_float(expected)) {
    throw TypeError(node->source_location,
                    "Float literal ({}) cannot be converted to type {}",
                    node->value, expected->kind());
  }

  if (!float_is_in_range(node->value, expected)) {
    throw TypeError(
        node->source_location,
        "Float literal ({}) cannot fit in type {} without data loss",
        node->value, expected->kind());
  }

  node->resolved_type = expected;
}

void TypeCheckVisitor::check_unary_expr(UnaryExpression* node, Type* expected) {
  auto rule = unary_op_rule(node->op);

  if (!(rule.type_flags & expected->flags()).any()) {
    throw TypeError(node->source_location,
                    "Unary operation {} invalid for type {}", node->op,
                    node->resolved_type->kind());
  }

  node->resolved_type = expected;

  check_expr(node->operand.get(), expected);
}

void TypeCheckVisitor::check_address_of_expr(AddressOfExpression* node,
                                             Type* expected) {
  if (expected->kind() != TypeKind::Pointer &&
      expected->kind() != TypeKind::Slice) {
    throw TypeError(node->source_location,
                    "Address of operator '&' returns a pointer or slice, where "
                    "{} was expected",
                    expected->kind());
  }

  verify_place_expr(node->place_expr.get(),
                    "Cannot use address of operator '&' on");

  auto type_place_expr = infer_expr(node->place_expr.get());
  node->place_type = type_place_expr;

  Type* base_actual{};
  Type* base_expected{};

  if (expected->kind() == TypeKind::Slice) {
    if (type_place_expr->kind() != TypeKind::Array) {
      throw TypeError(node->source_location,
                      "Cannot create a slice from addressing a non-array type");
    }

    auto arr = cast<ArrayType>(type_place_expr);
    base_actual = arr->base;
    base_expected = cast<SliceType>(expected)->base;
  } else {
    if (expected->kind() != TypeKind::Pointer) {
      throw TypeError(node->source_location,
                      "Address of operator '&' produces a pointer, but it was "
                      "incorrectly expected to produce {}",
                      expected->kind());
    }
    base_actual = type_place_expr;
    base_expected = cast<PointerType>(expected)->base;
  }

  // will need to be a deep comparison for pointers-to-pointers
  if (base_actual != base_expected) {
    throw TypeError(node->source_location,
                    "Expected place expression to have type {}. Got {}",
                    base_expected->kind(), base_actual->kind());
  }

  node->resolved_type = expected;
}

void TypeCheckVisitor::check_deref_expr(DereferenceExpression* node,
                                        Type* expected) {
  auto ptr = infer_expr(node->pointer.get());
  if (ptr->kind() != TypeKind::Pointer) {
    throw TypeError(node->source_location,
                    "Dereference operator '.*' only applies to pointer types. "
                    "Here it was applied to: {}",
                    ptr->kind());
  }

  auto ptr_type = cast<PointerType>(ptr);

  auto inner_type = ptr_type->base;
  if (inner_type != expected) {
    throw TypeError(node->source_location,
                    "Expected type {}, got {} from dereference expression",
                    expected->kind(), inner_type->kind());
  }

  node->resolved_type = expected;
}

void TypeCheckVisitor::check_array_type_expr(ArrayTypeExpression* node,
                                             Type* expected) {
  throw TypeError(node->source_location,
                  "Attempt to check {} expression against type {}",
                  node->kind(), expected->kind());
}

void TypeCheckVisitor::check_array_literal_expr(ArrayLiteralExpression* node,
                                                Type* expected) {
  if (expected->kind() != TypeKind::Array) {
    throw TypeError(node->source_location,
                    "Array literal found where {} was expected",
                    expected->kind());
  }

  auto array_type = cast<ArrayType>(expected);

  if (node->elements.size() != array_type->size) {
    throw TypeError(node->source_location,
                    "Target variable is [{}]{}, array literal value is size {}",
                    array_type->size, array_type->base->kind(),
                    node->elements.size());
  }

  for (const auto& element : node->elements) {
    check_expr(element.get(), array_type->base);
  }

  node->array_type = array_type;
  node->element_type = array_type->base;
}

void TypeCheckVisitor::check_array_access_expr(ArrayAccessExpression* node,
                                               Type* expected) {
  verify_place_expr(node->place_expr.get(),
                    "Cannot use array access operator '[]' on");

  auto place_type = infer_expr(node->place_expr.get());
  if (place_type->kind() != TypeKind::Array) {
    throw TypeError(node->source_location,
                    "Array access operator '[N]' only applies to array types. "
                    "Here it was applied to: {}",
                    place_type->kind());
  }

  // index needs to be int64
  check_expr(node->index_value.get(), context->type_interner.get_int64());
  auto array_type = cast<ArrayType>(place_type);

  if (node->index_value->kind() == NodeKind::IntLiteralExpression) {
    auto index = cast<IntLiteralExpression>(node->index_value.get());
    if (index->value >= array_type->size) {
      throw TypeError(node->source_location,
                      "Array size is {}, attempted to index outside that range "
                      "with literal {}",
                      array_type->size, index->value.convert_to<uint64_t>());
    }
  }

  auto inner_type = array_type->base;
  if (inner_type != expected) {
    throw TypeError(node->source_location,
                    "Expected type {}, got {} from array access expression",
                    expected->kind(), inner_type->kind());
  }

  node->array_type = array_type;
  node->resolved_type = inner_type;
}

void TypeCheckVisitor::check_dot_access_expr(DotAccessExpression* node,
                                             Type* expected) {
  verify_place_expr(node->place_expr.get(),
                    "Cannot use dot access operator '.' on");

  auto place_type = infer_expr(node->place_expr.get());
  if (place_type->kind() == TypeKind::Array ||
      place_type->kind() == TypeKind::Slice) {
    if (node->identifier == "length") {
      node->resolved_type = context->type_interner.get_int64();
      node->place_type = place_type;

      if (expected != node->resolved_type) {
        throw TypeError(
            node->source_location,
            "Expected {}, got {} in dot access expression on an array operand",
            expected->kind(), node->resolved_type->kind());
      }
      return;
    }

    throw TypeError(node->source_location, "Unknown field \"{}\" for type {}",
                    node->identifier, place_type->kind());

  } else {
    throw TypeError(node->source_location,
                    "Dot not implemented for non-array types");
  }
}

void TypeCheckVisitor::check_slice_type_expr(SliceTypeExpression* node,
                                             Type* expected) {
  throw TypeError(node->source_location,
                  "Attempt to check Slice type expression against type {}",
                  expected->kind());
}

void TypeCheckVisitor::check_expr(ASTNode* node, Type* expected) {
  switch (node->kind()) {
    case NodeKind::IntLiteralExpression:
      check_expr_int_literal(cast<IntLiteralExpression>(node), expected);
      break;
    case NodeKind::TypeExpression:
      check_expr_type_expr(cast<TypeExpression>(node), expected);
      break;
    case NodeKind::PointerTypeExpression:
      check_expr_pointer_type_expr(cast<PointerTypeExpression>(node), expected);
      break;
    case NodeKind::FunctionCall:
      check_expr_func_call(cast<FunctionCall>(node), expected);
      break;
    case NodeKind::VariableExpression:
      check_expr_var_expr(cast<VariableExpression>(node), expected);
      break;
    case NodeKind::BinaryExpression:
      check_expr_bin_expr(cast<BinaryExpression>(node), expected);
      break;
    case NodeKind::FloatLiteralExpression:
      check_expr_float_literal(cast<FloatLiteralExpression>(node), expected);
      break;
    case NodeKind::UnaryExpression:
      check_unary_expr(cast<UnaryExpression>(node), expected);
      break;
    case NodeKind::AddressOfExpression:
      check_address_of_expr(cast<AddressOfExpression>(node), expected);
      break;
    case NodeKind::DereferenceExpression:
      check_deref_expr(cast<DereferenceExpression>(node), expected);
      break;
    case NodeKind::ArrayTypeExpression:
      check_array_type_expr(cast<ArrayTypeExpression>(node), expected);
      break;

    case NodeKind::ArrayLiteralExpression:
      check_array_literal_expr(cast<ArrayLiteralExpression>(node), expected);
      break;

    case NodeKind::ArrayAccessExpression:
      check_array_access_expr(cast<ArrayAccessExpression>(node), expected);
      break;

    case NodeKind::DotAccessExpression:
      check_dot_access_expr(cast<DotAccessExpression>(node), expected);
      break;

    case NodeKind::SliceTypeExpression:
      check_slice_type_expr(cast<SliceTypeExpression>(node), expected);
      break;

    case NodeKind::CycleStatement:
    case NodeKind::BreakStatement:
    case NodeKind::LoopStatement:
    case NodeKind::BlockStatement:
    case NodeKind::IfStatement:
    case NodeKind::ReturnStatement:
    case NodeKind::ShowStatement:
    case NodeKind::VariableDeclarationStatement:
    case NodeKind::VariableAssignmentStatement:
    case NodeKind::Program:
    case NodeKind::FunctionDeclaration:
    case NodeKind::FunctionParameterStatement:
      throw TypeError(node->source_location,
                      "Shouldn't ever call check on a statement...");
  }
}

auto TypeCheckVisitor::infer_expr_int_literal(IntLiteralExpression* node)
    -> Type* {
  node->resolved_type = context->type_interner.get_int_literal();
  return node->resolved_type;
}

auto TypeCheckVisitor::infer_expr_type_expr(TypeExpression* node) -> Type* {
  auto result = context->type_interner.from_str(node->name);
  if (result == nullptr) {
    throw TypeError(node->source_location, "Type {} is not built in",
                    node->name);
  }

  return result;
}

auto TypeCheckVisitor::infer_expr_pointer_type_expr(PointerTypeExpression* node)
    -> Type* {
  auto base = infer_expr(node->base_type.get());
  auto pointer_type = context->type_interner.get_pointer(base);

  return pointer_type;
}

auto TypeCheckVisitor::infer_array_type_expr(ArrayTypeExpression* node)
    -> Type* {
  auto base = infer_expr(node->base_type.get());

  check_expr(node->size.get(), context->type_interner.get_int64());
  auto size = cast<IntLiteralExpression>(node->size.get());

  return context->type_interner.get_array(size->value.convert_to<uint64_t>(),
                                          base);
}

auto TypeCheckVisitor::infer_expr_func_call(FunctionCall* node) -> Type* {
  auto it = function_map.find(node->name);
  if (it == function_map.end()) {
    throw TypeError(node->source_location, "Call to undefined function \"{}\"",
                    node->name);
  }

  auto target_func = cast<FunctionType>(it->second);
  check_func_args(node, target_func);

  return target_func->return_type;
}

auto TypeCheckVisitor::infer_expr_var_expr(VariableExpression* node) -> Type* {
  auto found = variable_scope_stack.find(node->name);
  if (found == nullptr) {
    throw TypeError(node->source_location, "Usage of undefined variable \"{}\"",
                    node->name);
  }

  node->resolved_type = found;
  return found;
}

/*
If a literal is involved, resolve to either concrete type or the best matching
literal
 */
auto TypeCheckVisitor::resolve_literal_pair(const BinaryExpression* bin,
                                            Type** left, Type** right)
    -> Type* {
  auto it = LITERAL_PROMOTION_MAP.find(
      Pair{.left = (*left)->kind(), .right = (*right)->kind()});
  if (it == LITERAL_PROMOTION_MAP.end()) {
    throw TypeError(
        bin->source_location,
        "Left {} and right {} types are not compatible for operation {}",
        (*left)->kind(), (*right)->kind(), bin->op);
  }

  auto found = context->type_interner.from_kind(it->second);
  if (found == nullptr) {
    throw TypeError(bin->source_location, "Type {} is not a primitive",
                    it->second);
  }

  // push concrete type down if one is found
  if (!is_literal(found)) {
    if (is_literal(*left)) {
      check_expr(bin->lhs.get(), found);
    } else {
      check_expr(bin->rhs.get(), found);
    }
  }

  *left = found;
  *right = found;
  return found;
}

auto TypeCheckVisitor::infer_expr_bin_expr(BinaryExpression* node) -> Type* {
  auto left = infer_expr(node->lhs.get());
  auto right = infer_expr(node->rhs.get());

  Type* operand_type{};
  Type* resolved_type{};

  if (is_literal(left) || is_literal(right)) {
    operand_type = resolve_literal_pair(node, &left, &right);
  }

  if (left->kind() != right->kind()) {
    throw TypeError(node->source_location,
                    "Left {} and right {} types do not match for operation {}",
                    left->kind(), right->kind(), node->op);
  }

  auto rule = binary_op_rule(node->op);
  if (!(rule.type_flags & left->flags()).any()) {
    throw TypeError(node->source_location, "Operator {} invalid for type {}",
                    node->op, left->kind());
  }

  if (rule.return_type == BinaryReturnType::Bool) {
    resolved_type = context->type_interner.get_bool();

    // bool must resolve now - no further context above
    if (is_literal(left) && is_literal(right)) {
      operand_type =
          get_literal_default(left, node->source_location, this->context);

      check_expr(node->lhs.get(), operand_type);
      check_expr(node->rhs.get(), operand_type);
    } else {
      operand_type = left;
    }
  } else {
    if (operand_type == nullptr) {
      operand_type = left;
    }
    resolved_type = operand_type;
  }

  node->operand_type = operand_type;
  node->resolved_type = resolved_type;
  return resolved_type;
}

auto TypeCheckVisitor::infer_expr_float_literal(FloatLiteralExpression* node)
    -> Type* {
  return context->type_interner.get_float_literal();
}

auto TypeCheckVisitor::infer_unary_expr(UnaryExpression* node) -> Type* {
  node->resolved_type = infer_expr(node->operand.get());

  auto rule = unary_op_rule(node->op);
  if (!(rule.type_flags & node->resolved_type->flags()).any()) {
    throw TypeError(node->source_location,
                    "Unary operation {} invalid for type {}", node->op,
                    node->resolved_type->kind());
  }

  return node->resolved_type;
}

auto TypeCheckVisitor::infer_address_of_expr(AddressOfExpression* node)
    -> Type* {
  verify_place_expr(node->place_expr.get(),
                    "Cannot use address of operator '&' on");

  auto base = infer_expr(node->place_expr.get());
  node->place_type = base;

  // address of on an array yields a slice type
  Type* type{};
  if (base->kind() == TypeKind::Array) {
    auto array = cast<ArrayType>(base);
    type = context->type_interner.get_slice(array->base);
  } else {
    type = context->type_interner.get_pointer(base);
  }

  node->resolved_type = type;

  return type;
}

auto TypeCheckVisitor::infer_deref_expr(DereferenceExpression* node) -> Type* {
  auto ptr = infer_expr(node->pointer.get());
  if (ptr->kind() != TypeKind::Pointer) {
    throw TypeError(node->source_location,
                    "Dereference operator '.*' only applies to pointer types. "
                    "Here it was applied to: {}",
                    ptr->kind());
  }

  auto ptr_type = cast<PointerType>(ptr);

  node->resolved_type = ptr_type->base;

  return ptr_type->base;
}

auto TypeCheckVisitor::infer_array_literal_expr(ArrayLiteralExpression* node)
    -> Type* {
  if (node->elements.size() == 0) {
    throw TypeError(
        node->source_location,
        "Can't infer type from an empty array literal. Add a type annotation");
  }

  // find the first concrete type, and check every other element against it
  // worst case, we don't find a concrete type in the array.
  Type* element_type{};
  Type* literal_type = context->type_interner.get_int_literal();

  for (const auto& element : node->elements) {
    auto type = infer_expr(element.get());

    if (!is_literal(type)) {
      element_type = type;
      break;
    } else {
      // float literal supersedes int
      if (type->kind() == TypeKind::FloatLiteral)
        literal_type = context->type_interner.get_float_literal();
    }
  }

  // no concrete types found at all.
  if (element_type == nullptr) {
    element_type =
        get_literal_default(literal_type, node->source_location, this->context);
  }

  // check all the other elements are the same type
  for (const auto& element : node->elements) {
    check_expr(element.get(), element_type);
  }

  node->element_type = element_type;
  node->array_type =
      context->type_interner.get_array(node->elements.size(), element_type);

  return node->array_type;
}

auto TypeCheckVisitor::infer_array_access_expr(ArrayAccessExpression* node)
    -> Type* {
  verify_place_expr(node->place_expr.get(),
                    "Cannot use array access operator '[]' on");

  auto array = infer_expr(node->place_expr.get());
  if (array->kind() != TypeKind::Array) {
    throw TypeError(node->source_location,
                    "Array access operator '[N]' only applies to array types. "
                    "Here it was applied to: {}",
                    array->kind());
  }

  // index needs to be int64
  check_expr(node->index_value.get(), context->type_interner.get_int64());

  auto array_type = cast<ArrayType>(array);

  if (node->index_value->kind() == NodeKind::IntLiteralExpression) {
    auto index = cast<IntLiteralExpression>(node->index_value.get());
    if (index->value >= array_type->size) {
      throw TypeError(node->source_location,
                      "Array size is {}, attempted to index outside that range "
                      "with literal {}",
                      array_type->size, index->value.convert_to<uint64_t>());
    }
  }

  node->resolved_type = array_type->base;
  node->array_type = array_type;
  return array_type->base;
}

auto TypeCheckVisitor::infer_dot_access_expr(DotAccessExpression* node)
    -> Type* {
  verify_place_expr(node->place_expr.get(),
                    "Cannot use dot access operator '.' on");

  auto place_type = infer_expr(node->place_expr.get());
  if (place_type->kind() == TypeKind::Array ||
      place_type->kind() == TypeKind::Slice) {
    if (node->identifier == "length") {
      node->place_type = place_type;
      node->resolved_type = context->type_interner.get_int64();
      return node->resolved_type;
    }

    throw TypeError(node->source_location, "Unknown field \"{}\" for type {}",
                    node->identifier, place_type->kind());

  } else {
    throw TypeError(node->source_location,
                    "Dot not implemented for non-array types");
  }
}

auto TypeCheckVisitor::infer_slice_type_expr(SliceTypeExpression* node)
    -> Type* {
  auto base = infer_expr(node->base_type.get());
  auto slice_type = context->type_interner.get_slice(base);

  return slice_type;
}

auto TypeCheckVisitor::infer_expr(ASTNode* node) -> Type* {
  switch (node->kind()) {
    case NodeKind::IntLiteralExpression:
      return infer_expr_int_literal(cast<IntLiteralExpression>(node));
    case NodeKind::TypeExpression:
      return infer_expr_type_expr(cast<TypeExpression>(node));
    case NodeKind::PointerTypeExpression:
      return infer_expr_pointer_type_expr(cast<PointerTypeExpression>(node));
    case NodeKind::FunctionCall:
      return infer_expr_func_call(cast<FunctionCall>(node));
    case NodeKind::VariableExpression:
      return infer_expr_var_expr(cast<VariableExpression>(node));
    case NodeKind::BinaryExpression:
      return infer_expr_bin_expr(cast<BinaryExpression>(node));
    case NodeKind::FloatLiteralExpression:
      return infer_expr_float_literal(cast<FloatLiteralExpression>(node));
    case NodeKind::UnaryExpression:
      return infer_unary_expr(cast<UnaryExpression>(node));
    case NodeKind::AddressOfExpression:
      return infer_address_of_expr(cast<AddressOfExpression>(node));
    case NodeKind::DereferenceExpression:
      return infer_deref_expr(cast<DereferenceExpression>(node));
    case NodeKind::ArrayTypeExpression:
      return infer_array_type_expr(cast<ArrayTypeExpression>(node));
    case NodeKind::ArrayLiteralExpression:
      return infer_array_literal_expr(cast<ArrayLiteralExpression>(node));
    case NodeKind::ArrayAccessExpression:
      return infer_array_access_expr(cast<ArrayAccessExpression>(node));
    case NodeKind::DotAccessExpression:
      return infer_dot_access_expr(cast<DotAccessExpression>(node));
    case NodeKind::SliceTypeExpression:
      return infer_slice_type_expr(cast<SliceTypeExpression>(node));

    case NodeKind::CycleStatement:
    case NodeKind::BreakStatement:
    case NodeKind::LoopStatement:
    case NodeKind::IfStatement:
    case NodeKind::BlockStatement:
    case NodeKind::ReturnStatement:
    case NodeKind::ShowStatement:
    case NodeKind::VariableDeclarationStatement:
    case NodeKind::VariableAssignmentStatement:
    case NodeKind::Program:
    case NodeKind::FunctionDeclaration:
    case NodeKind::FunctionParameterStatement:
      throw TypeError(node->source_location,
                      "Shouldn't ever call check on a statement...");
  }
}

void TypeCheckVisitor::visit_statement_loop(LoopStatement* loop) {
  loop_depth += 1;

  visit_statement_node(loop->body.get());

  loop_depth -= 1;
}

void TypeCheckVisitor::visit_statement_break(BreakStatement* brk) {
  if (loop_depth == 0) {
    throw TypeError(brk->source_location,
                    "Break statement cannot appear outside a loop");
  }
}

void TypeCheckVisitor::visit_statement_cycle(CycleStatement* cycle) {
  if (loop_depth == 0) {
    throw TypeError(cycle->source_location,
                    "Cycle statement cannot appear outside a loop");
  }
}

void TypeCheckVisitor::visit_statement_param(
    FunctionParameterStatement* param) {
  param->type = infer_expr(param->type_identifier.get());
}

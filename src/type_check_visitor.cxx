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
      return (value >= 0) && (value <= UINT64_MAX);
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

auto verify_place_expr(Expression* node, std::string_view message) -> void {
  switch (node->expr_kind) {
    case ExpressionKind::Variable:
    case ExpressionKind::Dereference:
    case ExpressionKind::ArrayAccess:
      return;
    default:
      throw TypeError(node->source_location, "{} value expression: {}", message,
                      node->expr_kind);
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

auto TypeCheckVisitor::infer_expr_top_level(Expression* expr) -> Type* {
  auto resolved_type = infer_expr(expr);

  // if it's a literal, we need to default it and push the type back down
  if (is_literal(resolved_type)) {
    resolved_type = get_literal_default(resolved_type, expr->source_location,
                                        this->context);
    check_expr(expr, resolved_type);
  }

  return resolved_type;
}

void TypeCheckVisitor::visit_statement(VariableDeclarationStmt* stmt) {
  auto found = variable_scope_stack.find(stmt->name);

  if (found) {
    throw TypeError(stmt->source_location,
                    "Attempted re-stmtaration of variable \"{}\"", stmt->name);
  }

  // if there's a type annotation, drill it down into the value
  if (stmt->type_identifier) {
    stmt->declaration_type = infer_expr(stmt->type_identifier.get());

    check_expr(stmt->value.get(), stmt->declaration_type);
  } else {
    // otherwise infer it
    stmt->declaration_type = infer_expr_top_level(stmt->value.get());
  }

  variable_scope_stack.store(stmt->name, stmt->declaration_type);
}

void TypeCheckVisitor::visit_statement(IfStmt* ifstmt) {
  Type* expected = context->type_interner.get_bool();

  check_expr(ifstmt->condition.get(), expected);

  visit_statement(ifstmt->if_then.get());

  if (ifstmt->if_else) {
    visit_statement(ifstmt->if_else.get());
  }
}

auto TypeCheckVisitor::block_statement(
    std::vector<std::unique_ptr<Statement>>& statements) -> void {
  for (const auto& stmt : statements) {
    visit_statement(stmt.get());
  }
}

void TypeCheckVisitor::visit_statement(BlockStmt* block) {
  variable_scope_stack.push();

  block_statement(block->statements);

  variable_scope_stack.pop();
}

void TypeCheckVisitor::visit_statement(VariableAssignmentStmt* var) {
  verify_place_expr(var->place_expr.get(), "Cannot assign to");
  auto type_place_expr = infer_expr(var->place_expr.get());
  var->assignment_type = type_place_expr;

  check_expr(var->value_expr.get(), type_place_expr);
}

void TypeCheckVisitor::visit_statement(ProgramStmt* prog) {
  for (auto& fn : prog->functions) {
    visit_statement(fn.get());
  }
}

void TypeCheckVisitor::visit_statement(FunctionDeclarationStmt* fn) {
  this->current_function = fn;
  // annotate the params
  for (auto& param : fn->parameters) {
    visit_statement(param.get());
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
        cast_stmt<FunctionParameterStmt>(fn->parameters.at(index).get());
    param_span[index] = param->type;
  }

  fn->resolved_type =
      context->type_interner.get_function(return_type, param_span);

  variable_scope_stack.push();

  // inject func params into scope
  for (const auto& param : fn->parameters) {
    auto func_param = cast_stmt<FunctionParameterStmt>(param.get());
    variable_scope_stack.store(func_param->name, func_param->type);
  }

  auto statements = cast_stmt<BlockStmt>(fn->statements.get());
  block_statement(statements->statements);

  variable_scope_stack.pop();

  function_map[fn->name] = fn->resolved_type;
}

void TypeCheckVisitor::visit_statement(ShowStmt* show) {
  show->expr_type = infer_expr_top_level(show->expr.get());
}

void TypeCheckVisitor::visit_statement(ReturnStmt* ret) {
  if (current_function == nullptr)
    throw std::runtime_error("Current function is nullptr!");

  if (current_function->resolved_type->return_type !=
      context->type_interner.get_unit()) {
    check_expr(ret->expr.get(), current_function->resolved_type->return_type);
  }

  ret->expr_type = current_function->resolved_type->return_type;
}

/// Recursive visitor for statements.
void TypeCheckVisitor::visit_statement(Statement* stmt) {
  switch (stmt->stmt_kind) {
    case StatementKind::FunctionDeclaration:
      visit_statement(cast_stmt<FunctionDeclarationStmt>(stmt));
      break;
    case StatementKind::Program:
      visit_statement(cast_stmt<ProgramStmt>(stmt));
      break;
    case StatementKind::VariableAssignment:
      visit_statement(cast_stmt<VariableAssignmentStmt>(stmt));
      break;
    case StatementKind::VariableDeclaration:
      visit_statement(cast_stmt<VariableDeclarationStmt>(stmt));
      break;
    case StatementKind::Show:
      visit_statement(cast_stmt<ShowStmt>(stmt));
      break;
    case StatementKind::Return:
      visit_statement(cast_stmt<ReturnStmt>(stmt));
      break;
    case StatementKind::If:
      visit_statement(cast_stmt<IfStmt>(stmt));
      break;
    case StatementKind::Block:
      visit_statement(cast_stmt<BlockStmt>(stmt));
      break;
    case StatementKind::Loop:
      visit_statement(cast_stmt<LoopStmt>(stmt));
      break;
    case StatementKind::Break:
      visit_statement(cast_stmt<BreakStmt>(stmt));
      break;
    case StatementKind::Cycle:
      visit_statement(cast_stmt<CycleStmt>(stmt));
      break;
    case StatementKind::FunctionParameter:
      visit_statement(cast_stmt<FunctionParameterStmt>(stmt));
      break;
    case StatementKind::Expression: {
      auto expr_stmt = cast_stmt<ExpressionStmt>(stmt);
      check_expr(cast_expr<FunctionCallExpr>(expr_stmt->expr.get()),
                 context->type_interner.get_unit());
      break;
    }
  }
}

void TypeCheckVisitor::check_expr(IntLiteralExpr* node, Type* expected) {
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

void TypeCheckVisitor::check_expr(TypeExpr* node, Type* expected) {
  throw TypeError(node->source_location,
                  "Attempt to check Type expression {} against type {}",
                  node->name, expected->kind());
}

void TypeCheckVisitor::check_expr(PointerTypeExpr* node, Type* expected) {
  throw TypeError(node->source_location,
                  "Attempt to check PointerType expression against type {}",
                  expected->kind());
}

void TypeCheckVisitor::check_func_args(FunctionCallExpr* call,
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

void TypeCheckVisitor::check_expr(FunctionCallExpr* node, Type* expected) {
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

void TypeCheckVisitor::check_expr(VariableExpr* node, Type* expected) {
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

void TypeCheckVisitor::check_expr(BinaryExpr* node, Type* expected) {
  // bool operators have a different operand type to resolved type
  auto rule = binary_op_rule(node->op);

  if (rule.return_type == BinaryReturnType::Bool) {
    // bools get inferred since their resolved type isn't related to the operand
    // type
    infer_expr(node);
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

void TypeCheckVisitor::check_expr(FloatLiteralExpr* node, Type* expected) {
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

void TypeCheckVisitor::check_expr(UnaryExpr* node, Type* expected) {
  auto rule = unary_op_rule(node->op);

  if (!expected->flags().test(TypeFlag::Signed) &&
      node->op == UnaryOperation::Negative) {
    throw TypeError(node->source_location,
                    "You can't assign a negative number to unsigned type {}",
                    expected->kind());
  }

  if (!(rule.type_flags & expected->flags()).any()) {
    throw TypeError(node->source_location,
                    "Unary operation {} invalid for type {}", node->op,
                    node->resolved_type->kind());
  }

  node->resolved_type = expected;
  check_expr(node->operand.get(), expected);
}

void TypeCheckVisitor::check_expr(AddressOfExpr* node, Type* expected) {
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

void TypeCheckVisitor::check_expr(DereferenceExpr* node, Type* expected) {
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

void TypeCheckVisitor::check_expr(ArrayTypeExpr* node, Type* expected) {
  throw TypeError(node->source_location,
                  "Attempt to check {} expression against type {}",
                  node->expr_kind, expected->kind());
}

void TypeCheckVisitor::check_expr(ArrayLiteralExpr* node, Type* expected) {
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

void TypeCheckVisitor::check_expr(IndexExpr* node, Type* expected) {
  auto inner_type = infer_array_access(node);

  if (inner_type != expected) {
    throw TypeError(node->source_location,
                    "Expected type {}, got {} from array access expression",
                    expected->kind(), inner_type->kind());
  }

  node->resolved_type = inner_type;
}

void TypeCheckVisitor::check_expr(DotAccessExpr* node, Type* expected) {
  verify_place_expr(node->place_expr.get(),
                    "Cannot use dot access operator '.' on");

  auto place_type = infer_expr(node->place_expr.get());
  if (place_type->kind() == TypeKind::Array ||
      place_type->kind() == TypeKind::Slice) {
    if (node->identifier == "length") {
      node->resolved_type = context->type_interner.get_uint64();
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

void TypeCheckVisitor::check_expr(SliceTypeExpr* node, Type* expected) {
  throw TypeError(node->source_location,
                  "Attempt to check Slice type expression against type {}",
                  expected->kind());
}

void TypeCheckVisitor::check_expr(SliceExpr* node, Type* expected) {
  auto inner_type = infer_slice_expr(node);
  auto type = context->type_interner.get_slice(inner_type);

  if (type != expected) {
    throw TypeError(node->source_location,
                    "Expected type {}, got {} from slice expression",
                    expected->kind(), inner_type->kind());
  }

  node->resolved_type = type;
}

void TypeCheckVisitor::check_expr(StringLiteralExpr* node, Type* expected) {
  Type* base{};
  switch (expected->kind()) {
    case TypeKind::Array: {
      auto array_type = cast<ArrayType>(expected);
      if (array_type->size != node->value.length()) {
        throw TypeError(
            node->source_location,
            "String literal of size {} won't fit in array of size {}",
            node->value.length(), array_type->size);
      }

      base = array_type->base;
      node->resolved_type = array_type;
      break;
    }

    case TypeKind::Slice: {
      auto slice_type = cast<SliceType>(expected);
      base = slice_type->base;
      node->resolved_type = slice_type;
      break;
    }

    default: {
      throw TypeError(node->source_location,
                      "Cannot coerce string literal to type {}",
                      expected->kind());
    }
  }

  if (base != context->type_interner.get_uint8()) {
    throw TypeError(node->source_location,
                    "String literal base type has to be UInt8, expected {}",
                    base->kind());
  }
}

void TypeCheckVisitor::check_expr(Expression* expr, Type* expected) {
  switch (expr->expr_kind) {
    case ExpressionKind::IntLiteral:
      check_expr(cast_expr<IntLiteralExpr>(expr), expected);
      break;
    case ExpressionKind::Type:
      check_expr(cast_expr<TypeExpr>(expr), expected);
      break;
    case ExpressionKind::PointerType:
      check_expr(cast_expr<PointerTypeExpr>(expr), expected);
      break;
    case ExpressionKind::FunctionCall:
      check_expr(cast_expr<FunctionCallExpr>(expr), expected);
      break;
    case ExpressionKind::Variable:
      check_expr(cast_expr<VariableExpr>(expr), expected);
      break;
    case ExpressionKind::Binary:
      check_expr(cast_expr<BinaryExpr>(expr), expected);
      break;
    case ExpressionKind::FloatLiteral:
      check_expr(cast_expr<FloatLiteralExpr>(expr), expected);
      break;
    case ExpressionKind::Unary:
      check_expr(cast_expr<UnaryExpr>(expr), expected);
      break;
    case ExpressionKind::AddressOf:
      check_expr(cast_expr<AddressOfExpr>(expr), expected);
      break;
    case ExpressionKind::Dereference:
      check_expr(cast_expr<DereferenceExpr>(expr), expected);
      break;
    case ExpressionKind::ArrayType:
      check_expr(cast_expr<ArrayTypeExpr>(expr), expected);
      break;

    case ExpressionKind::ArrayLiteral:
      check_expr(cast_expr<ArrayLiteralExpr>(expr), expected);
      break;

    case ExpressionKind::ArrayAccess:
      check_expr(cast_expr<IndexExpr>(expr), expected);
      break;

    case ExpressionKind::DotAccess:
      check_expr(cast_expr<DotAccessExpr>(expr), expected);
      break;

    case ExpressionKind::SliceType:
      check_expr(cast_expr<SliceTypeExpr>(expr), expected);
      break;

    case ExpressionKind::Slice:
      check_expr(cast_expr<SliceExpr>(expr), expected);
      break;

    case ExpressionKind::StringLiteral:
      check_expr(cast_expr<StringLiteralExpr>(expr), expected);
      break;
  }
}

auto TypeCheckVisitor::infer_expr(IntLiteralExpr* node) -> Type* {
  node->resolved_type = context->type_interner.get_int_literal();
  return node->resolved_type;
}

auto TypeCheckVisitor::infer_expr(TypeExpr* node) -> Type* {
  auto result = context->type_interner.from_str(node->name);
  if (result == nullptr) {
    throw TypeError(node->source_location, "Type {} is not built in",
                    node->name);
  }

  return result;
}

auto TypeCheckVisitor::infer_expr(PointerTypeExpr* node) -> Type* {
  auto base = infer_expr(node->base_type.get());
  auto pointer_type = context->type_interner.get_pointer(base);

  return pointer_type;
}

auto TypeCheckVisitor::infer_expr(ArrayTypeExpr* node) -> Type* {
  auto base = infer_expr(node->base_type.get());

  check_expr(node->size.get(), context->type_interner.get_int64());
  auto size = cast_expr<IntLiteralExpr>(node->size.get());

  return context->type_interner.get_array(size->value.convert_to<uint64_t>(),
                                          base);
}

auto TypeCheckVisitor::infer_expr(FunctionCallExpr* node) -> Type* {
  auto it = function_map.find(node->name);
  if (it == function_map.end()) {
    throw TypeError(node->source_location, "Call to undefined function \"{}\"",
                    node->name);
  }

  auto target_func = cast<FunctionType>(it->second);
  check_func_args(node, target_func);

  return target_func->return_type;
}

auto TypeCheckVisitor::infer_expr(VariableExpr* node) -> Type* {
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
auto TypeCheckVisitor::resolve_literal_pair(const BinaryExpr* bin, Type** left,
                                            Type** right) -> Type* {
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

auto TypeCheckVisitor::infer_expr(BinaryExpr* node) -> Type* {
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

auto TypeCheckVisitor::infer_expr(FloatLiteralExpr* node) -> Type* {
  return context->type_interner.get_float_literal();
}

auto TypeCheckVisitor::infer_expr(UnaryExpr* node) -> Type* {
  node->resolved_type = infer_expr(node->operand.get());

  auto rule = unary_op_rule(node->op);
  if (!(rule.type_flags & node->resolved_type->flags()).any()) {
    throw TypeError(node->source_location,
                    "Unary operation {} invalid for type {}", node->op,
                    node->resolved_type->kind());
  }

  return node->resolved_type;
}

auto TypeCheckVisitor::infer_expr(AddressOfExpr* node) -> Type* {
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

auto TypeCheckVisitor::infer_expr(DereferenceExpr* node) -> Type* {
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

auto TypeCheckVisitor::infer_expr(ArrayLiteralExpr* node) -> Type* {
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

auto TypeCheckVisitor::infer_slice_expr(SliceExpr* node) -> Type* {
  verify_place_expr(node->place_expr.get(), "Cannot use slice");

  auto place_type = infer_expr(node->place_expr.get());
  if (!place_type->flags().test(TypeFlag::Indexable)) {
    throw TypeError(
        node->source_location,
        "Slice operator '[start:end]' only applies to indexable types. "
        "Here it was applied to: {}",
        place_type->kind());
  }

  node->place_type = place_type;

  // Same rules as indexes
  auto uint64 = context->type_interner.get_uint64();
  if (node->start_expr) check_expr(node->start_expr.get(), uint64);
  if (node->end_expr) check_expr(node->end_expr.get(), uint64);

  Type* inner_type;
  if (place_type->kind() == TypeKind::Array) {
    auto array_type = cast<ArrayType>(place_type);
    auto start_literal = node->start_expr && node->start_expr->expr_kind ==
                                                 ExpressionKind::IntLiteral;
    auto end_literal = node->end_expr &&
                       node->end_expr->expr_kind == ExpressionKind::IntLiteral;

    if (start_literal || end_literal) {
      IntLiteralExpr* start{};
      IntLiteralExpr* end{};

      if (start_literal) {
        start = cast_expr<IntLiteralExpr>(node->start_expr.get());
        if (start->value > array_type->size) {
          throw TypeError(
              node->source_location,
              "Array size is {}, attempted to slice outside that range "
              "with start value {}",
              array_type->size, start->value.convert_to<uint64_t>());
        }
      }

      if (end_literal) {
        end = cast_expr<IntLiteralExpr>(node->end_expr.get());
        if (end->value > array_type->size) {
          throw TypeError(
              node->source_location,
              "Array size is {}, attempted to slice outside that range "
              "with end value {}",
              array_type->size, end->value.convert_to<uint64_t>());
        }
      }

      if (start_literal && end_literal) {
        if (start->value > end->value) {
          throw TypeError(node->source_location,
                          "Invalid slice indices: [{} > {}]",
                          start->value.convert_to<uint64_t>(),
                          end->value.convert_to<uint64_t>());
        }
      }
    }

    inner_type = array_type->base;
  } else if (place_type->kind() == TypeKind::Slice) {
    auto slice_type = cast<SliceType>(place_type);
    inner_type = slice_type->base;
  } else {
    throw TypeError(node->source_location,
                    "Access not implemented for type: {}", place_type->kind());
  }

  return inner_type;
}

auto TypeCheckVisitor::infer_array_access(IndexExpr* node) -> Type* {
  verify_place_expr(node->place_expr.get(),
                    "Cannot use array access operator '[]' on");

  auto place_type = infer_expr(node->place_expr.get());
  if (!place_type->flags().test(TypeFlag::Indexable)) {
    throw TypeError(
        node->source_location,
        "Array access operator '[N]' only applies to indexable types. "
        "Here it was applied to: {}",
        place_type->kind());
  }

  node->place_type = place_type;

  // index needs to be uint64
  check_expr(node->index_value.get(), context->type_interner.get_uint64());

  Type* inner_type;
  if (place_type->kind() == TypeKind::Array) {
    auto array_type = cast<ArrayType>(place_type);

    if (node->index_value->expr_kind == ExpressionKind::IntLiteral) {
      auto index = cast_expr<IntLiteralExpr>(node->index_value.get());
      if (index->value >= array_type->size) {
        throw TypeError(
            node->source_location,
            "Array size is {}, attempted to index outside that range "
            "with literal {}",
            array_type->size, index->value.convert_to<uint64_t>());
      }
    }

    inner_type = array_type->base;
  } else if (place_type->kind() == TypeKind::Slice) {
    auto slice_type = cast<SliceType>(place_type);
    inner_type = slice_type->base;
  } else {
    throw TypeError(node->source_location,
                    "Access not implemented for type: {}", place_type->kind());
  }

  return inner_type;
}

auto TypeCheckVisitor::infer_expr(IndexExpr* node) -> Type* {
  auto inner_type = infer_array_access(node);

  node->resolved_type = inner_type;
  return inner_type;
}

auto TypeCheckVisitor::infer_expr(DotAccessExpr* node) -> Type* {
  verify_place_expr(node->place_expr.get(),
                    "Cannot use dot access operator '.' on");

  auto place_type = infer_expr(node->place_expr.get());
  if (place_type->kind() == TypeKind::Array ||
      place_type->kind() == TypeKind::Slice) {
    if (node->identifier == "length") {
      node->place_type = place_type;
      node->resolved_type = context->type_interner.get_uint64();
      return node->resolved_type;
    }

    throw TypeError(node->source_location, "Unknown field \"{}\" for type {}",
                    node->identifier, place_type->kind());

  } else {
    throw TypeError(node->source_location,
                    "Dot not implemented for non-array types");
  }
}

auto TypeCheckVisitor::infer_expr(SliceTypeExpr* node) -> Type* {
  auto base = infer_expr(node->base_type.get());
  auto slice_type = context->type_interner.get_slice(base);

  return slice_type;
}

auto TypeCheckVisitor::infer_expr(SliceExpr* node) -> Type* {
  auto inner_type = infer_slice_expr(node);

  node->resolved_type = context->type_interner.get_slice(inner_type);
  return node->resolved_type;
}

auto TypeCheckVisitor::infer_expr(StringLiteralExpr* node) -> Type* {
  auto type =
      context->type_interner.get_slice(context->type_interner.get_uint8());
  node->resolved_type = type;
  return type;
}

auto TypeCheckVisitor::infer_expr(Expression* expr) -> Type* {
  switch (expr->expr_kind) {
    case ExpressionKind::IntLiteral:
      return infer_expr(cast_expr<IntLiteralExpr>(expr));
    case ExpressionKind::Type:
      return infer_expr(cast_expr<TypeExpr>(expr));
    case ExpressionKind::PointerType:
      return infer_expr(cast_expr<PointerTypeExpr>(expr));
    case ExpressionKind::FunctionCall:
      return infer_expr(cast_expr<FunctionCallExpr>(expr));
    case ExpressionKind::Variable:
      return infer_expr(cast_expr<VariableExpr>(expr));
    case ExpressionKind::Binary:
      return infer_expr(cast_expr<BinaryExpr>(expr));
    case ExpressionKind::FloatLiteral:
      return infer_expr(cast_expr<FloatLiteralExpr>(expr));
    case ExpressionKind::Unary:
      return infer_expr(cast_expr<UnaryExpr>(expr));
    case ExpressionKind::AddressOf:
      return infer_expr(cast_expr<AddressOfExpr>(expr));
    case ExpressionKind::Dereference:
      return infer_expr(cast_expr<DereferenceExpr>(expr));
    case ExpressionKind::ArrayType:
      return infer_expr(cast_expr<ArrayTypeExpr>(expr));
    case ExpressionKind::ArrayLiteral:
      return infer_expr(cast_expr<ArrayLiteralExpr>(expr));
    case ExpressionKind::ArrayAccess:
      return infer_expr(cast_expr<IndexExpr>(expr));
    case ExpressionKind::DotAccess:
      return infer_expr(cast_expr<DotAccessExpr>(expr));
    case ExpressionKind::SliceType:
      return infer_expr(cast_expr<SliceTypeExpr>(expr));
    case ExpressionKind::Slice:
      return infer_expr(cast_expr<SliceExpr>(expr));
    case ExpressionKind::StringLiteral:
      return infer_expr(cast_expr<StringLiteralExpr>(expr));
  }
}

void TypeCheckVisitor::visit_statement(LoopStmt* loop) {
  loop_depth += 1;

  visit_statement(loop->body.get());

  loop_depth -= 1;
}

void TypeCheckVisitor::visit_statement(BreakStmt* brk) {
  if (loop_depth == 0) {
    throw TypeError(brk->source_location,
                    "Break statement cannot appear outside a loop");
  }
}

void TypeCheckVisitor::visit_statement(CycleStmt* cycle) {
  if (loop_depth == 0) {
    throw TypeError(cycle->source_location,
                    "Cycle statement cannot appear outside a loop");
  }
}

void TypeCheckVisitor::visit_statement(FunctionParameterStmt* param) {
  param->type = infer_expr(param->type_identifier.get());
}

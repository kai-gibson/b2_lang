#include "print_visitor.h"

void PrintVisitor::print_type(Type* resolved_type, const std::string& name) {
  if (!resolved_type) return;

  auto print_node = printer.add_node(name);
  printer.add_value(resolved_type->kind());

  if (resolved_type->kind() == TypeKind::Pointer) {
    auto base = cast<PointerType>(resolved_type)->base;
    print_type(base, "BaseType");
  } else if (resolved_type->kind() == TypeKind::Function) {
    auto func = cast<FunctionType>(resolved_type);
    print_type(func->return_type, "ReturnType");

    for (auto param : func->parameters) {
      print_type(param, "ParamType");
    }
  } else if (resolved_type->kind() == TypeKind::Slice) {
    auto base = cast<SliceType>(resolved_type)->base;
    print_type(base, "BaseType");
  } else if (resolved_type->kind() == TypeKind::Array) {
    auto base = cast<ArrayType>(resolved_type)->base;
    print_type(base, "BaseType");
  }
}

void PrintVisitor::visit(Expression* expr) {
  switch (expr->expr_kind) {
    case ExpressionKind::FloatLiteral:
      visit(cast_expr<FloatLiteralExpr>(expr));
      return;
    case ExpressionKind::Binary:
      visit(cast_expr<BinaryExpr>(expr));
      return;
    case ExpressionKind::Variable:
      visit(cast_expr<VariableExpr>(expr));
      return;
    case ExpressionKind::FunctionCall:
      visit(cast_expr<FunctionCallExpr>(expr));
      return;
    case ExpressionKind::Type:
      visit(cast_expr<TypeExpr>(expr));
      return;
    case ExpressionKind::PointerType:
      visit(cast_expr<PointerTypeExpr>(expr));
      return;
    case ExpressionKind::ArrayType:
      visit(cast_expr<ArrayTypeExpr>(expr));
      return;
    case ExpressionKind::IntLiteral:
      visit(cast_expr<IntLiteralExpr>(expr));
      return;
    case ExpressionKind::Unary:
      visit(cast_expr<UnaryExpr>(expr));
      return;
    case ExpressionKind::AddressOf:
      visit(cast_expr<AddressOfExpr>(expr));
      return;
    case ExpressionKind::Dereference:
      visit(cast_expr<DereferenceExpr>(expr));
      return;
    case ExpressionKind::ArrayLiteral:
      visit(cast_expr<ArrayLiteralExpr>(expr));
      return;
    case ExpressionKind::ArrayAccess:
      visit(cast_expr<IndexExpr>(expr));
      return;
    case ExpressionKind::DotAccess:
      visit(cast_expr<DotAccessExpr>(expr));
      return;
    case ExpressionKind::SliceType:
      visit(cast_expr<SliceTypeExpr>(expr));
      return;
    case ExpressionKind::Slice:
      visit(cast_expr<SliceExpr>(expr));
      return;
    case ExpressionKind::StringLiteral:
      visit(cast_expr<StringLiteralExpr>(expr));
      return;
  }
}

void PrintVisitor::visit(Statement* stmt) {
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

void PrintVisitor::visit(Node* node) {
  switch (node->node_kind) {
    case NodeKind::Expression: {
      visit(cast_node<Expression>(node));
      return;
    }
    case NodeKind::Statement: {
      visit(cast_node<Statement>(node));
      return;
    }
  }
}

void PrintVisitor::visit(FloatLiteralExpr* expr) {
  auto print_node = printer.add_node("FloatLiteral");
  printer.add_value(std::to_string(expr->value));
  print_type(expr->resolved_type);
}

void PrintVisitor::visit(IntLiteralExpr* expr) {
  auto print_node = printer.add_node("IntLiteralExpression");
  printer.add_value(expr->value.str());
  print_type(expr->resolved_type);
}

void PrintVisitor::visit(BinaryExpr* expr) {
  auto print_node = printer.add_node("BinaryExpression");
  printer.add_value(expr->op);
  print_type(expr->resolved_type);
  print_type(expr->operand_type, "OperandType");

  visit(expr->lhs.get());
  visit(expr->rhs.get());
}

void PrintVisitor::visit(VariableExpr* expr) {
  auto print_node = printer.add_node("VariableExpression");
  printer.add_string_value(expr->name);
  print_type(expr->resolved_type);
}

void PrintVisitor::visit(VariableDeclarationStmt* stmt) {
  auto print_node = printer.add_node("VariableDeclarationStatement");
  printer.add_string_value(stmt->name);
  print_type(stmt->declaration_type, "DeclarationType");

  visit(stmt->value.get());

  if (stmt->type_identifier) {
    visit(stmt->type_identifier.get());
  }
}

void PrintVisitor::visit(VariableAssignmentStmt* stmt) {
  auto print_node = printer.add_node("VarAssign");
  visit(stmt->place_expr.get());
  visit(stmt->value_expr.get());
}

void PrintVisitor::visit(ShowStmt* stmt) {
  auto print_node = printer.add_node("Show");
  visit(stmt->expr.get());
}

void PrintVisitor::visit(FunctionDeclarationStmt* func) {
  auto print_node = printer.add_node("FunctionDeclaration");
  printer.add_string_value(func->name);

  if (func->return_type) visit(func->return_type.get());
  print_type(func->resolved_type);

  for (const auto& param : func->parameters) visit(param.get());
  visit(func->statements.get());
}

void PrintVisitor::visit(FunctionCallExpr* call) {
  auto print_node = printer.add_node("FunctionCall");
  printer.add_string_value(call->name);

  for (const auto& arg : call->arguments) visit(arg.argument.get());
}

void PrintVisitor::visit(ProgramStmt* program) {
  auto print_node = printer.add_node("Program");
  for (const auto& func : program->functions) {
    visit(func.get());
  }
}

void PrintVisitor::visit(ReturnStmt* ret) {
  auto print_node = printer.add_node("ReturnStatement");
  visit(ret->expr.get());
}

void PrintVisitor::visit(TypeExpr* ret) {
  auto print_node = printer.add_node("TypeExpression");
  printer.add_value(ret->name);
}

void PrintVisitor::visit(IfStmt* ifstmt) {
  auto print_node = printer.add_node("IfStatement");
  {
    auto cond = printer.add_node("Cond");
    visit(ifstmt->condition.get());
  }

  {
    auto if_then = printer.add_node("IfThen");
    visit(ifstmt->if_then.get());
  }

  if (ifstmt->if_else) {
    auto else_then = printer.add_node("IfElse");
    visit(ifstmt->if_else.get());
  }
}

void PrintVisitor::visit(BlockStmt* block) {
  for (const auto& stmt : block->statements) {
    visit(stmt.get());
  }
}

void PrintVisitor::visit(LoopStmt* loop) {
  auto loop_stmt = printer.add_node("Loop");

  visit(loop->body.get());
}

void PrintVisitor::visit(BreakStmt* loop) {
  auto loop_stmt = printer.add_node("Break");
}

void PrintVisitor::visit(CycleStmt* cycle) {
  auto loop_stmt = printer.add_node("Cycle");
}

void PrintVisitor::visit(PointerTypeExpr* ptr) {
  auto loop_stmt = printer.add_node("PointerTypeExpression");
  visit(ptr->base_type.get());
}

void PrintVisitor::visit(ArrayTypeExpr* arr) {
  auto node = printer.add_node(arr->expr_kind);
  visit(arr->size.get());
  visit(arr->base_type.get());
}

void PrintVisitor::visit(UnaryExpr* unary_expr) {
  auto node = printer.add_node("UnaryExpression");
  printer.add_value(unary_expr->op);
  print_type(unary_expr->resolved_type);
  visit(unary_expr->operand.get());
}

void PrintVisitor::visit(AddressOfExpr* addr) {
  auto node = printer.add_node(addr->expr_kind);
  print_type(addr->resolved_type);
  visit(addr->place_expr.get());
}

void PrintVisitor::visit(DereferenceExpr* addr) {
  auto node = printer.add_node(addr->expr_kind);
  print_type(addr->resolved_type);
  visit(addr->pointer.get());
}

void PrintVisitor::visit(FunctionParameterStmt* param) {
  auto node = printer.add_node(param->stmt_kind);
  print_type(param->type);

  if (param->type_identifier != nullptr) visit(param->type_identifier.get());
}

void PrintVisitor::visit(ArrayLiteralExpr* array) {
  auto node = printer.add_node(array->expr_kind);
  for (const auto& element : array->elements) {
    visit(element.get());
  }
}

void PrintVisitor::visit(IndexExpr* access) {
  auto node = printer.add_node(access->expr_kind);
  print_type(access->resolved_type);

  visit(access->place_expr.get());
  visit(access->index_value.get());
}

void PrintVisitor::visit(DotAccessExpr* access) {
  auto node = printer.add_node(access->expr_kind);
  print_type(access->resolved_type);
  print_type(access->place_type, "PlaceType");

  visit(access->place_expr.get());
  printer.add_string_value(access->identifier);
}

void PrintVisitor::visit(SliceTypeExpr* slice) {
  auto loop_stmt = printer.add_node(slice->expr_kind);
  visit(slice->base_type.get());
}

void PrintVisitor::visit(SliceExpr* slice) {
  auto node = printer.add_node(slice->expr_kind);
  print_type(slice->resolved_type);

  visit(slice->place_expr.get());
  if (slice->start_expr) visit(slice->start_expr.get());
  if (slice->end_expr) visit(slice->end_expr.get());
}

void PrintVisitor::visit(ExpressionStmt* stmt) { visit(stmt->expr.get()); }
void PrintVisitor::visit(StringLiteralExpr* expr) {
  auto node = printer.add_node(expr->expr_kind);
  printer.add_string_value(expr->value);
  print_type(expr->resolved_type);
}

#include "parser.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "ast.h"
#include "compile_error.h"
#include "node.h"

TEST(ParserTest, ParsesIntLiteralVarAssignment) {
  Node root;
  ASSERT_NO_FATAL_FAILURE(parse_simple_expression("x = 1234", root));
  auto decl = cast<VariableDeclarationStatement>(root.get());
  auto value = cast<IntLiteralExpression>(decl->value.get());

  ASSERT_EQ(value->value, 1234);
  EXPECT_EQ(decl->name, "x");
}

TEST(ParserTest, ParsesFloatLiteralVarAssignment) {
  Node root;
  ASSERT_NO_FATAL_FAILURE(parse_simple_expression("x = 35.131", root));
  auto decl = cast<VariableDeclarationStatement>(root.get());

  auto value = cast<FloatLiteralExpression>(decl->value.get());

  ASSERT_FLOAT_EQ(value->value, 35.131);
  EXPECT_EQ(decl->name, "x");
}

TEST(ParserTest, ParsesIntAdditionVarAssignment) {
  Node root;
  ASSERT_NO_FATAL_FAILURE(parse_simple_expression("x = 123 + 321", root));

  auto decl = cast<VariableDeclarationStatement>(root.get());

  auto value = cast<BinaryExpression>(decl->value.get());

  ASSERT_EQ(value->op, BinaryOperation::Add);

  auto left = cast<IntLiteralExpression>(value->lhs.get());
  auto right = cast<IntLiteralExpression>(value->rhs.get());

  ASSERT_EQ(left->value, 123);
  EXPECT_EQ(right->value, 321);
}

TEST(ParserTest, ParsesFloatAdditionVarAssignment) {
  Node root;
  ASSERT_NO_FATAL_FAILURE(parse_simple_expression("x = 1.23 + 2.34", root));
  auto decl = cast<VariableDeclarationStatement>(root.get());

  auto value = cast<BinaryExpression>(decl->value.get());
  ASSERT_EQ(value->op, BinaryOperation::Add);

  auto left = cast<FloatLiteralExpression>(value->lhs.get());
  auto right = cast<FloatLiteralExpression>(value->rhs.get());

  ASSERT_FLOAT_EQ(left->value, 1.23);
  EXPECT_FLOAT_EQ(right->value, 2.34);
}

TEST(ParserTest, ParsesShowStatement) {
  Node root;
  ASSERT_NO_FATAL_FAILURE(parse_simple_expression("show 123", root));
  auto show = cast<ShowStatement>(root.get());

  auto value = cast<IntLiteralExpression>(show->expr.get());

  ASSERT_EQ(value->value, 123);
}

TEST(ParserTest, ParsesSetStatement) {
  Nodes stmts;
  ASSERT_NO_FATAL_FAILURE(parse_statements("x = 10\nset x = 12", stmts));
  ASSERT_EQ(stmts.size(), 2);

  auto assign = cast<VariableAssignmentStatement>(stmts.at(1).get());
  auto place_expr = cast<VariableExpression>(assign->place_expr.get());
  auto value_expr = cast<IntLiteralExpression>(assign->value_expr.get());

  ASSERT_EQ(place_expr->name, "x");
  EXPECT_EQ(value_expr->value, 12);
}

TEST(ParserTest, ParsesMultiplication) {
  Node expr;
  ASSERT_NO_FATAL_FAILURE(parse_simple_expression("x = 10 * 20", expr));
  auto assign = cast<VariableDeclarationStatement>(expr.get());

  auto mult = cast<BinaryExpression>(assign->value.get());
  ASSERT_EQ(mult->op, BinaryOperation::Multiply);

  auto left = cast<IntLiteralExpression>(mult->lhs.get());
  auto right = cast<IntLiteralExpression>(mult->rhs.get());

  ASSERT_EQ(assign->name, "x");
  EXPECT_EQ(left->value, 10);
  EXPECT_EQ(right->value, 20);
}

TEST(ParserTest, ParsesDivision) {
  PARSE_EXPR(expr, "x = 10 / 20");

  auto assign = cast<VariableDeclarationStatement>(expr.get());

  auto div = cast<BinaryExpression>(assign->value.get());
  ASSERT_EQ(div->op, BinaryOperation::Divide);
  auto left = cast<IntLiteralExpression>(div->lhs.get());
  auto right = cast<IntLiteralExpression>(div->rhs.get());

  ASSERT_EQ(assign->name, "x");
  EXPECT_EQ(left->value, 10);
  EXPECT_EQ(right->value, 20);
}

TEST(ParserTest, ParsesVariableIncrement) {
  Nodes stmts;
  ASSERT_NO_FATAL_FAILURE(parse_statements("x = 12\nset x = x * 2", stmts));
  ASSERT_EQ(stmts.size(), 2);

  auto declare = cast<VariableDeclarationStatement>(stmts.at(0).get());

  ASSERT_EQ(declare->name, "x");
  auto value = cast<IntLiteralExpression>(declare->value.get())->value;

  ASSERT_EQ(value, 12);

  auto assign = cast<VariableAssignmentStatement>(stmts.at(1).get());
  auto place_expr = cast<VariableExpression>(assign->place_expr.get());
  auto add_value_expr = cast<BinaryExpression>(assign->value_expr.get());
  ASSERT_EQ(place_expr->name, "x");

  auto left = cast<VariableExpression>(add_value_expr->lhs.get());
  auto right = cast<IntLiteralExpression>(add_value_expr->rhs.get());

  ASSERT_EQ(left->name, "x");
  ASSERT_EQ(right->value, 2);
}

TEST(ParserTest, ParsesTypedVariableDeclaration) {
  PARSE_EXPR(node, "x: Int32 = 1234");
  ASSERT_NO_FATAL_FAILURE(parse_simple_expression("x: Int32 = 1234", node));

  auto decl = cast<VariableDeclarationStatement>(node.get());

  ASSERT_EQ(decl->name, "x");
  ASSERT_NE(decl->type_identifier, nullptr);

  auto type = cast<TypeExpression>(decl->type_identifier.get());
  ASSERT_EQ(type->name, "Int32");
}

TEST(ParserTest, ParsesParenExpression) {
  PARSE_EXPR(root, "x = 5 * (2 + 3)");

  auto decl = cast<VariableDeclarationStatement>(root.get());
  ASSERT_EQ(decl->name, "x");

  auto mult = cast<BinaryExpression>(decl->value.get());
  ASSERT_EQ(mult->op, BinaryOperation::Multiply);

  auto left_mult = cast<IntLiteralExpression>(mult->lhs.get());
  ASSERT_EQ(left_mult->value, 5);

  auto add = cast<BinaryExpression>(mult->rhs.get());
  ASSERT_EQ(add->op, BinaryOperation::Add);

  auto left_add = cast<IntLiteralExpression>(add->lhs.get());
  EXPECT_EQ(left_add->value, 2);

  auto right_add = cast<IntLiteralExpression>(add->rhs.get());
  EXPECT_EQ(right_add->value, 3);
}

TEST(ParserTest, ParsesMultAddOrder) {
  PARSE_EXPR(root, "x = 2 + 3 * 4");
  auto decl = cast<VariableDeclarationStatement>(root.get());
  ASSERT_EQ(decl->name, "x");

  auto add = cast<BinaryExpression>(decl->value.get());
  ASSERT_EQ(add->op, BinaryOperation::Add);

  auto left_add = cast<IntLiteralExpression>(add->lhs.get());
  ASSERT_EQ(left_add->value, 2);

  auto mult = cast<BinaryExpression>(add->rhs.get());
  ASSERT_EQ(mult->op, BinaryOperation::Multiply);

  auto mult_left = cast<IntLiteralExpression>(mult->lhs.get());
  ASSERT_EQ(mult_left->value, 3);

  auto mult_right = cast<IntLiteralExpression>(mult->rhs.get());
  ASSERT_EQ(mult_right->value, 4);
}

TEST(ParserTest, ParsesSimpleFunction) {
  constexpr auto program = R"(
    func one()
      return
    end

    func main() -> Int32
      return 33
    end
  )";

  Nodes nodes;
  parse_functions(program, nodes);
  ASSERT_EQ(nodes.size(), 2);

  auto one = cast<FunctionDeclaration>(nodes.at(0).get());
  ASSERT_EQ(one->name, "one");

  auto stmts = cast<BlockStatement>(one->statements.get());
  ASSERT_EQ(stmts->statements.size(), 1);

  auto ret_unit = cast<ReturnStatement>(stmts->statements.at(0).get());
  ASSERT_EQ(ret_unit->expr, nullptr);

  auto main = cast<FunctionDeclaration>(nodes.at(1).get());
  ASSERT_EQ(main->name, "main");

  auto main_block = cast<BlockStatement>(main->statements.get());
  ASSERT_EQ(main_block->statements.size(), 1);

  auto ret_call = cast<ReturnStatement>(main_block->statements.at(0).get());
  auto int_lit = cast<IntLiteralExpression>(ret_call->expr.get());
  ASSERT_EQ(int_lit->value, 33);
}

using ::testing::AnyOf;
using ::testing::HasSubstr;

// negative cases
TEST(ParserTest, ThrowsOnUnclosedParenthesis) {
  try {
    PARSE_EXPR(root, "x = 10 * (2 + 3");
  } catch (ParseError& err) {
    EXPECT_THAT(err.what(), HasSubstr("Expected ')'"));
  }
}

TEST(ParserTest, ThrowsOnReturnValInUnitFunc) {
  try {
    PARSE_FNS(root, R"(
      func main()
        return 22
      end
    )");
  } catch (ParseError& err) {
    EXPECT_THAT(err.what(), HasSubstr("Unexpected statement: IntLiteral"));
  }
}

TEST(ParserTest, ThrowsOnUnknownType) {
  try {
    PARSE_EXPR(root, "x: FakeType = 123");
  } catch (ParseError& err) {
    EXPECT_THAT(err.what(), HasSubstr("Unknown type: FakeType"));
  }
}

TEST(ParserTest, ThrowsOnUnknownExpression) {
  try {
    PARSE_EXPR(root, "x = fafewafefdddf");
  } catch (ParseError& err) {
    EXPECT_THAT(err.what(), HasSubstr("Unexpected primary expression"));
  }
}

TEST(ParserTest, ThrowsOnUnknownStatement) {
  try {
    PARSE_EXPR(root, "*");
  } catch (ParseError& err) {
    EXPECT_THAT(err.what(), HasSubstr("Unexpected statement"));
  }
}

TEST(ParserTest, ThrowsOnMissingCommaFuncParams) {
  try {
    PARSE_FNS(fns, R"(
      func sum(a: Int32 b: Int32) -> Int32
        return a + b
      end

      func main() -> Int32
        return 0
      end
    )");
  } catch (ParseError& err) {
    EXPECT_THAT(err.what(), HasSubstr("Expected: Comma, got: Identifier"));
  }
}

TEST(ParserTest, ParsesElseIfStatement) {
  auto program = R"(
    x = 5
  
    if x > 5
      show 1 
    elseif x < 5
      show 2 
    else
      show 3 
    end
  )";

  PARSE_STMTS(stmts, program);
  ASSERT_EQ(stmts.size(), 2);

  auto if_stmt = cast<IfStatement>(stmts.at(1).get());

  ASSERT_NO_FATAL_FAILURE(cast<BinaryExpression>(if_stmt->condition.get()));

  auto if_block = cast<BlockStatement>(if_stmt->if_then.get());
  ASSERT_EQ(if_block->statements.size(), 1);

  ASSERT_NO_FATAL_FAILURE(
      cast<ShowStatement>(if_block->statements.at(0).get()));

  auto if_else = cast<IfStatement>(if_stmt->if_else.get());

  ASSERT_NO_FATAL_FAILURE(cast<BinaryExpression>(if_else->condition.get()));

  auto if_else_block = cast<BlockStatement>(if_else->if_then.get());
  ASSERT_EQ(if_else_block->statements.size(), 1);
  cast<ShowStatement>(if_block->statements.at(0).get());

  auto else_block = cast<BlockStatement>(if_else->if_else.get());
  ASSERT_EQ(else_block->statements.size(), 1);
  cast<ShowStatement>(if_block->statements.at(0).get());
}

TEST(ParserTest, ParsesLoopStatement) {
  auto program = R"(
    x = 1

    loop 
      set x = x + 1
      if x == 5 break end
    end

    return x
  )";

  PARSE_STMTS(stmts, program);
  ASSERT_EQ(stmts.size(), 3);

  auto loop = cast<LoopStatement>(stmts.at(1).get());
  auto block = cast<BlockStatement>(loop->body.get());

  ASSERT_EQ(block->statements.size(), 2);

  auto assign =
      cast<VariableAssignmentStatement>(block->statements.at(0).get());
  auto place_expr = cast<VariableExpression>(assign->place_expr.get());
  auto add_value_expr = cast<BinaryExpression>(assign->value_expr.get());
  auto left = cast<VariableExpression>(add_value_expr->lhs.get());
  auto right = cast<IntLiteralExpression>(add_value_expr->rhs.get());

  ASSERT_EQ(place_expr->name, "x");
  ASSERT_EQ(left->name, "x");
  ASSERT_EQ(right->value, 1);

  ASSERT_NO_FATAL_FAILURE(cast<IfStatement>(block->statements.at(1).get()));
}

TEST(ParserTest, ParsesLoopWithCycleStatement) {
  auto program = R"(
    x = 1
  
    loop 
      set x = x + 1
      if x == 5 cycle end
      if x >= 5 break end
    end
  
    return x
  )";

  PARSE_STMTS(stmts, program);
  ASSERT_EQ(stmts.size(), 3);

  auto loop = cast<LoopStatement>(stmts.at(1).get());
  auto block = cast<BlockStatement>(loop->body.get());

  ASSERT_EQ(block->statements.size(), 3);

  auto if_cycle = cast<IfStatement>(block->statements.at(1).get());

  auto if_block = cast<BlockStatement>(if_cycle->if_then.get());

  ASSERT_NO_FATAL_FAILURE(
      cast<CycleStatement>(if_block->statements.at(0).get()));
}

TEST(ParserTest, ParsesPointerTypeDecl) {
  PARSE_EXPR(node, "pointer: *Int32 = 0");

  auto assign = cast<VariableDeclarationStatement>(node.get());
  auto pointer_t = cast<PointerTypeExpression>(assign->type_identifier.get());
  auto type_id = cast<TypeExpression>(pointer_t->base_type.get());

  ASSERT_EQ(type_id->name, "Int32");
}

TEST(ParserTest, ParsersNotExpression) {
  PARSE_EXPR(node, "x = not (1 == 1)");

  auto assign = cast<VariableDeclarationStatement>(node.get());
  auto not_ = cast<UnaryExpression>(assign->value.get());
  auto bin_expr = cast<BinaryExpression>(not_->operand.get());

  ASSERT_NO_FATAL_FAILURE(cast<IntLiteralExpression>(bin_expr->lhs.get()));
  ASSERT_NO_FATAL_FAILURE(cast<IntLiteralExpression>(bin_expr->rhs.get()));
}

TEST(ParserTest, ParsersNegativeExpression) {
  PARSE_EXPR(node, "x = -1");

  auto assign = cast<VariableDeclarationStatement>(node.get());
  auto negative = cast<UnaryExpression>(assign->value.get());
  ASSERT_NO_FATAL_FAILURE(cast<IntLiteralExpression>(negative->operand.get()));
}

TEST(ParserTest, ParsersNegativeExpressionFloat) {
  PARSE_EXPR(node, "x = -1.0");

  auto assign = cast<VariableDeclarationStatement>(node.get());
  auto negative = cast<UnaryExpression>(assign->value.get());
  ASSERT_NO_FATAL_FAILURE(
      cast<FloatLiteralExpression>(negative->operand.get()));
}

TEST(ParserTest, ParsesAddressOfExpr) {
  PARSE_STMTS(stmts, R"(
    x = 10
    ptr = &x
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto decl_x = cast<VariableDeclarationStatement>(stmts.at(0).get());
  ASSERT_NO_FATAL_FAILURE(cast<IntLiteralExpression>(decl_x->value.get()));

  auto decl_ptr = cast<VariableDeclarationStatement>(stmts.at(1).get());
  ASSERT_NO_FATAL_FAILURE(cast<AddressOfExpression>(decl_ptr->value.get()));
}

TEST(ParserTest, ParsesDereferenceExpr) {
  PARSE_STMTS(stmts, R"(
    x = 10
    ptr = &x
    show ptr.*
  )");

  ASSERT_EQ(stmts.size(), 3);
  auto decl_x = cast<VariableDeclarationStatement>(stmts.at(0).get());
  ASSERT_NO_FATAL_FAILURE(cast<IntLiteralExpression>(decl_x->value.get()));

  auto decl_ptr = cast<VariableDeclarationStatement>(stmts.at(1).get());
  ASSERT_NO_FATAL_FAILURE(cast<AddressOfExpression>(decl_ptr->value.get()));

  auto show_stmt = cast<ShowStatement>(stmts.at(2).get());
  auto deref = cast<DereferenceExpression>(show_stmt->expr.get());
  ASSERT_NO_FATAL_FAILURE(cast<VariableExpression>(deref->pointer.get()));
}

TEST(ParserTest, ParsesFuncParams) {
  PARSE_FNS(fns, R"(
    func sum(a: Int32, b: Int64)
    end

    func main()
    end
  )");

  ASSERT_EQ(fns.size(), 2);

  auto sum_func = cast<FunctionDeclaration>(fns.at(0).get());
  ASSERT_EQ(sum_func->parameters.size(), 2);

  auto param_a =
      cast<FunctionParameterStatement>(sum_func->parameters.at(0).get());
  ASSERT_EQ(param_a->name, "a");

  auto type_param_a = cast<TypeExpression>(param_a->type_identifier.get());
  ASSERT_EQ(type_param_a->name, "Int32");

  auto param_b =
      cast<FunctionParameterStatement>(sum_func->parameters.at(1).get());
  ASSERT_EQ(param_b->name, "b");

  auto type_param_b = cast<TypeExpression>(param_b->type_identifier.get());
  ASSERT_EQ(type_param_b->name, "Int64");
}

TEST(ParserTest, ParsesFuncReturn) {
  PARSE_FNS(fns, R"(
    func sum() -> Int32
      return 1
    end

    func main()
    end
  )");

  ASSERT_EQ(fns.size(), 2);
  auto sum_func = cast<FunctionDeclaration>(fns.at(0).get());

  auto return_type = cast<TypeExpression>(sum_func->return_type.get());
  ASSERT_EQ(return_type->name, "Int32");
}

TEST(ParserTest, ParsesFuncCallWithArgs) {
  PARSE_FNS(fns, R"(
    func sum(a: Int32, b: Int32) -> Int32
      return a + b
    end

    func main() -> Int32
      return sum(1, 2)
    end
  )");

  ASSERT_EQ(fns.size(), 2);
  auto main = cast<FunctionDeclaration>(fns.at(1).get());
  auto statements = cast<BlockStatement>(main->statements.get());

  ASSERT_EQ(statements->statements.size(), 1);
  auto ret = cast<ReturnStatement>(statements->statements.at(0).get());
  auto call = cast<FunctionCall>(ret->expr.get());

  ASSERT_EQ(call->arguments.size(), 2);

  auto a = cast<IntLiteralExpression>(call->arguments.at(0).argument.get());
  auto b = cast<IntLiteralExpression>(call->arguments.at(1).argument.get());
  ASSERT_EQ(a->value, 1);
  ASSERT_EQ(b->value, 2);
}

TEST(ParserTest, ParsesUnitFuncCall) {
  PARSE_FNS(fns, R"(
    func change(i: *Int32)
      set i.* = 10
    end

    func main() -> Int32
      x = 8
      change(&x)

      return 0
    end
  )");

  ASSERT_EQ(fns.size(), 2);
  auto change = cast<FunctionDeclaration>(fns.at(0).get());
  auto statements = cast<BlockStatement>(change->statements.get());
  ASSERT_EQ(statements->statements.size(), 1);

  auto assign =
      cast<VariableAssignmentStatement>(statements->statements.at(0).get());

  auto place_expr = cast<DereferenceExpression>(assign->place_expr.get());
  auto pointer = cast<VariableExpression>(place_expr->pointer.get());
  ASSERT_EQ(pointer->name, "i");

  auto lit = cast<IntLiteralExpression>(assign->value_expr.get());
  ASSERT_EQ(lit->value, 10);

  auto main = cast<FunctionDeclaration>(fns.at(1).get());
  auto main_stmts = cast<BlockStatement>(main->statements.get());
  ASSERT_EQ(main_stmts->statements.size(), 3);

  auto x_decl =
      cast<VariableDeclarationStatement>(main_stmts->statements.at(0).get());
  ASSERT_EQ(x_decl->name, "x");

  auto x_lit = cast<IntLiteralExpression>(x_decl->value.get());
  ASSERT_EQ(x_lit->value, 8);

  auto change_call = cast<FunctionCall>(main_stmts->statements.at(1).get());
  ASSERT_EQ(change_call->name, "change");

  ASSERT_EQ(change_call->arguments.size(), 1);

  auto arg =
      cast<AddressOfExpression>(change_call->arguments.at(0).argument.get());
  auto arg_ref = cast<VariableExpression>(arg->place_expr.get());

  ASSERT_EQ(arg_ref->name, "x");

  auto ret = cast<ReturnStatement>(main_stmts->statements.at(2).get());
  auto zero = cast<IntLiteralExpression>(ret->expr.get());
  ASSERT_EQ(zero->value, 0);
}

TEST(ParserTest, ParsesArrayTypeExpr) {
  PARSE_FNS(fns, R"(
    func arr() -> [3]Float64 end

    func main() -> Int32
    end
  )");

  ASSERT_EQ(fns.size(), 2);
  auto arr_fn = cast<FunctionDeclaration>(fns.at(0).get());

  auto ret_type = cast<ArrayTypeExpression>(arr_fn->return_type.get());
  auto int_lit = cast<IntLiteralExpression>(ret_type->size.get());
  ASSERT_EQ(int_lit->value, 3);

  auto base_type = cast<TypeExpression>(ret_type->base_type.get());
  ASSERT_EQ(base_type->name, "Float64");
}

TEST(ParserTest, ParsesArrayLiteral) {
  PARSE_EXPR(assign, R"(
      arr = [1, 2, 3]
  )");

  auto arr_decl = cast<VariableDeclarationStatement>(assign.get());
  ASSERT_EQ(arr_decl->name, "arr");

  auto array_literal = cast<ArrayLiteralExpression>(arr_decl->value.get());
  ASSERT_EQ(array_literal->elements.size(), 3);

  auto a = cast<IntLiteralExpression>(array_literal->elements.at(0).get());
  auto b = cast<IntLiteralExpression>(array_literal->elements.at(1).get());
  auto c = cast<IntLiteralExpression>(array_literal->elements.at(2).get());

  ASSERT_EQ(a->value, 1);
  ASSERT_EQ(b->value, 2);
  ASSERT_EQ(c->value, 3);
}

TEST(ParserTest, ParsesArrayLiteralVarExpr) {
  PARSE_STMTS(stmts, R"(
      x = 1
      y = 2
      z = 3
      
      arr = [x, y, z]
  )");

  ASSERT_EQ(stmts.size(), 4);

  auto arr_decl = cast<VariableDeclarationStatement>(stmts.at(3).get());
  ASSERT_EQ(arr_decl->name, "arr");

  auto array_literal = cast<ArrayLiteralExpression>(arr_decl->value.get());
  ASSERT_EQ(array_literal->elements.size(), 3);

  auto x = cast<VariableExpression>(array_literal->elements.at(0).get());
  auto y = cast<VariableExpression>(array_literal->elements.at(1).get());
  auto z = cast<VariableExpression>(array_literal->elements.at(2).get());

  ASSERT_EQ(x->name, "x");
  ASSERT_EQ(y->name, "y");
  ASSERT_EQ(z->name, "z");
}

TEST(ParserTest, ParsesArrayLiteralFloatExpr) {
  PARSE_STMTS(stmts, R"(
      arr = [12.3, 45.6, 89.9]
  )");

  ASSERT_EQ(stmts.size(), 1);

  auto arr_decl = cast<VariableDeclarationStatement>(stmts.at(0).get());
  ASSERT_EQ(arr_decl->name, "arr");

  auto array_literal = cast<ArrayLiteralExpression>(arr_decl->value.get());
  ASSERT_EQ(array_literal->elements.size(), 3);

  auto x = cast<FloatLiteralExpression>(array_literal->elements.at(0).get());
  auto y = cast<FloatLiteralExpression>(array_literal->elements.at(1).get());
  auto z = cast<FloatLiteralExpression>(array_literal->elements.at(2).get());

  ASSERT_EQ(x->value, 12.3);
  ASSERT_EQ(y->value, 45.6);
  ASSERT_EQ(z->value, 89.9);
}

TEST(ParserTest, ParsesArrayAccessExpr) {
  PARSE_STMTS(stmts, R"(
    arr = [1, 2, 3]
    val = arr[1]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto arr_decl = cast<VariableDeclarationStatement>(stmts.at(0).get());
  auto arr_literal = cast<ArrayLiteralExpression>(arr_decl->value.get());
  ASSERT_EQ(arr_literal->elements.size(), 3);

  auto val_decl = cast<VariableDeclarationStatement>(stmts.at(1).get());
  auto arr_access = cast<ArrayAccessExpression>(val_decl->value.get());

  auto place_expr = cast<VariableExpression>(arr_access->place_expr.get());
  ASSERT_EQ(place_expr->name, "arr");

  auto index = cast<IntLiteralExpression>(arr_access->index_value.get());
  ASSERT_EQ(index->value, 1);
}

TEST(ParserTest, ParsesSliceTypeExpr) {
  PARSE_STMTS(stmts, R"(
    arr = [1, 2, 3]
    slice: []Int32 = &arr
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto slice_decl = cast<VariableDeclarationStatement>(stmts.at(1).get());
  ASSERT_NE(slice_decl->type_identifier, nullptr);

  auto slice_type =
      cast<SliceTypeExpression>(slice_decl->type_identifier.get());
  ASSERT_EQ(slice_type->base_type->kind(), NodeKind::TypeExpression);

  auto base_type = cast<TypeExpression>(slice_type->base_type.get());
  ASSERT_EQ(base_type->name, "Int32");
}

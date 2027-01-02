#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "ast.h"
#include "compile_error.h"
#include "node.h"

TEST(ParserTest, ParsesIntLiteralVarAssignment) {
  StmtNode root;
  ASSERT_NO_FATAL_FAILURE(parse_statement("x = 1234", root));
  auto decl = cast_stmt<VariableDeclarationStmt>(root.get());
  auto value = cast_expr<IntLiteralExpr>(decl->value.get());

  ASSERT_EQ(value->value, 1234);
  EXPECT_EQ(decl->name, "x");
}

TEST(ParserTest, ParsesFloatLiteralVarAssignment) {
  StmtNode root;
  ASSERT_NO_FATAL_FAILURE(parse_statement("x = 35.131", root));
  auto decl = cast_stmt<VariableDeclarationStmt>(root.get());
  auto value = cast_expr<FloatLiteralExpr>(decl->value.get());

  ASSERT_FLOAT_EQ(value->value, 35.131);
  EXPECT_EQ(decl->name, "x");
}

TEST(ParserTest, ParsesIntAdditionVarAssignment) {
  StmtNode root;
  ASSERT_NO_FATAL_FAILURE(parse_statement("x = 123 + 321", root));

  auto decl = cast_stmt<VariableDeclarationStmt>(root.get());
  auto value = cast_expr<BinaryExpr>(decl->value.get());

  ASSERT_EQ(value->op, BinaryOperation::Add);

  auto left = cast_expr<IntLiteralExpr>(value->lhs.get());
  auto right = cast_expr<IntLiteralExpr>(value->rhs.get());

  ASSERT_EQ(left->value, 123);
  EXPECT_EQ(right->value, 321);
}

TEST(ParserTest, ParsesFloatAdditionVarAssignment) {
  StmtNode root;
  ASSERT_NO_FATAL_FAILURE(parse_statement("x = 1.23 + 2.34", root));
  auto decl = cast_stmt<VariableDeclarationStmt>(root.get());

  auto value = cast_expr<BinaryExpr>(decl->value.get());
  ASSERT_EQ(value->op, BinaryOperation::Add);

  auto left = cast_expr<FloatLiteralExpr>(value->lhs.get());
  auto right = cast_expr<FloatLiteralExpr>(value->rhs.get());

  ASSERT_FLOAT_EQ(left->value, 1.23);
  EXPECT_FLOAT_EQ(right->value, 2.34);
}

TEST(ParserTest, ParsesShowStmt) {
  StmtNode root;
  ASSERT_NO_FATAL_FAILURE(parse_statement("show 123", root));
  auto show = cast_stmt<ShowStmt>(root.get());

  auto value = cast_expr<IntLiteralExpr>(show->expr.get());

  ASSERT_EQ(value->value, 123);
}

TEST(ParserTest, ParsesSetStmt) {
  Nodes stmts;
  ASSERT_NO_FATAL_FAILURE(parse_statements("x = 10\nset x = 12", stmts));
  ASSERT_EQ(stmts.size(), 2);

  auto assign = cast_stmt<VariableAssignmentStmt>(stmts.at(1).get());
  auto place_expr = cast_expr<VariableExpr>(assign->place_expr.get());
  auto value_expr = cast_expr<IntLiteralExpr>(assign->value_expr.get());

  ASSERT_EQ(place_expr->name, "x");
  EXPECT_EQ(value_expr->value, 12);
}

TEST(ParserTest, ParsesMultiplication) {
  StmtNode stmt;
  ASSERT_NO_FATAL_FAILURE(parse_statement("x = 10 * 20", stmt));
  auto assign = cast_stmt<VariableDeclarationStmt>(stmt.get());

  auto mult = cast_expr<BinaryExpr>(assign->value.get());
  ASSERT_EQ(mult->op, BinaryOperation::Multiply);

  auto left = cast_expr<IntLiteralExpr>(mult->lhs.get());
  auto right = cast_expr<IntLiteralExpr>(mult->rhs.get());

  ASSERT_EQ(assign->name, "x");
  EXPECT_EQ(left->value, 10);
  EXPECT_EQ(right->value, 20);
}

TEST(ParserTest, ParsesDivision) {
  PARSE_STMT(expr, "x = 10 / 20");

  auto assign = cast_stmt<VariableDeclarationStmt>(expr.get());

  auto div = cast_expr<BinaryExpr>(assign->value.get());
  ASSERT_EQ(div->op, BinaryOperation::Divide);
  auto left = cast_expr<IntLiteralExpr>(div->lhs.get());
  auto right = cast_expr<IntLiteralExpr>(div->rhs.get());

  ASSERT_EQ(assign->name, "x");
  EXPECT_EQ(left->value, 10);
  EXPECT_EQ(right->value, 20);
}

TEST(ParserTest, ParsesVariableIncrement) {
  Nodes stmts;
  ASSERT_NO_FATAL_FAILURE(parse_statements("x = 12\nset x = x * 2", stmts));
  ASSERT_EQ(stmts.size(), 2);

  auto declare = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());

  ASSERT_EQ(declare->name, "x");
  auto value = cast_expr<IntLiteralExpr>(declare->value.get())->value;

  ASSERT_EQ(value, 12);

  auto assign = cast_stmt<VariableAssignmentStmt>(stmts.at(1).get());
  auto place_expr = cast_expr<VariableExpr>(assign->place_expr.get());
  auto add_value_expr = cast_expr<BinaryExpr>(assign->value_expr.get());
  ASSERT_EQ(place_expr->name, "x");

  auto left = cast_expr<VariableExpr>(add_value_expr->lhs.get());
  auto right = cast_expr<IntLiteralExpr>(add_value_expr->rhs.get());

  ASSERT_EQ(left->name, "x");
  ASSERT_EQ(right->value, 2);
}

TEST(ParserTest, ParsesTypedVariableDeclaration) {
  PARSE_STMT(node, "x: Int32 = 1234");
  ASSERT_NO_FATAL_FAILURE(parse_statement("x: Int32 = 1234", node));

  auto decl = cast_stmt<VariableDeclarationStmt>(node.get());

  ASSERT_EQ(decl->name, "x");
  ASSERT_NE(decl->type_identifier, nullptr);

  auto type = cast_expr<TypeExpr>(decl->type_identifier.get());
  ASSERT_EQ(type->name, "Int32");
}

TEST(ParserTest, ParsesParenExpr) {
  PARSE_STMT(root, "x = 5 * (2 + 3)");

  auto decl = cast_stmt<VariableDeclarationStmt>(root.get());
  ASSERT_EQ(decl->name, "x");

  auto mult = cast_expr<BinaryExpr>(decl->value.get());
  ASSERT_EQ(mult->op, BinaryOperation::Multiply);

  auto left_mult = cast_expr<IntLiteralExpr>(mult->lhs.get());
  ASSERT_EQ(left_mult->value, 5);

  auto add = cast_expr<BinaryExpr>(mult->rhs.get());
  ASSERT_EQ(add->op, BinaryOperation::Add);

  auto left_add = cast_expr<IntLiteralExpr>(add->lhs.get());
  EXPECT_EQ(left_add->value, 2);

  auto right_add = cast_expr<IntLiteralExpr>(add->rhs.get());
  EXPECT_EQ(right_add->value, 3);
}

TEST(ParserTest, ParsesMultAddOrder) {
  PARSE_STMT(root, "x = 2 + 3 * 4");
  auto decl = cast_stmt<VariableDeclarationStmt>(root.get());
  ASSERT_EQ(decl->name, "x");

  auto add = cast_expr<BinaryExpr>(decl->value.get());
  ASSERT_EQ(add->op, BinaryOperation::Add);

  auto left_add = cast_expr<IntLiteralExpr>(add->lhs.get());
  ASSERT_EQ(left_add->value, 2);

  auto mult = cast_expr<BinaryExpr>(add->rhs.get());
  ASSERT_EQ(mult->op, BinaryOperation::Multiply);

  auto mult_left = cast_expr<IntLiteralExpr>(mult->lhs.get());
  ASSERT_EQ(mult_left->value, 3);

  auto mult_right = cast_expr<IntLiteralExpr>(mult->rhs.get());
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

  auto one = cast_stmt<FunctionDeclarationStmt>(nodes.at(0).get());
  ASSERT_EQ(one->name, "one");

  auto stmts = cast_stmt<BlockStmt>(one->statements.get());
  ASSERT_EQ(stmts->statements.size(), 1);

  auto ret_unit = cast_stmt<ReturnStmt>(stmts->statements.at(0).get());
  ASSERT_EQ(ret_unit->expr, nullptr);

  auto main = cast_stmt<FunctionDeclarationStmt>(nodes.at(1).get());
  ASSERT_EQ(main->name, "main");

  auto main_block = cast_stmt<BlockStmt>(main->statements.get());
  ASSERT_EQ(main_block->statements.size(), 1);

  auto ret_call = cast_stmt<ReturnStmt>(main_block->statements.at(0).get());
  auto int_lit = cast_expr<IntLiteralExpr>(ret_call->expr.get());
  ASSERT_EQ(int_lit->value, 33);
}

using ::testing::AnyOf;
using ::testing::HasSubstr;

// negative cases
TEST(ParserTest, ThrowsOnUnclosedParenthesis) {
  try {
    PARSE_STMT(root, "x = 10 * (2 + 3");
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
    PARSE_STMT(root, "x: FakeType = 123");
  } catch (ParseError& err) {
    EXPECT_THAT(err.what(), HasSubstr("Unknown type: FakeType"));
  }
}

TEST(ParserTest, ThrowsOnUnknownExpr) {
  try {
    PARSE_STMT(root, "x = fafewafefdddf");
  } catch (ParseError& err) {
    EXPECT_THAT(err.what(), HasSubstr("Unexpected primary expression"));
  }
}

TEST(ParserTest, ThrowsOnUnknownStmt) {
  try {
    PARSE_STMT(root, "*");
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

TEST(ParserTest, ParsesElseIfStmt) {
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

  auto if_stmt = cast_stmt<IfStmt>(stmts.at(1).get());

  ASSERT_NO_FATAL_FAILURE(cast_expr<BinaryExpr>(if_stmt->condition.get()));

  auto if_block = cast_stmt<BlockStmt>(if_stmt->if_then.get());
  ASSERT_EQ(if_block->statements.size(), 1);

  ASSERT_NO_FATAL_FAILURE(
      cast_stmt<ShowStmt>(if_block->statements.at(0).get()));

  auto if_else = cast_stmt<IfStmt>(if_stmt->if_else.get());

  ASSERT_NO_FATAL_FAILURE(cast_expr<BinaryExpr>(if_else->condition.get()));

  auto if_else_block = cast_stmt<BlockStmt>(if_else->if_then.get());
  ASSERT_EQ(if_else_block->statements.size(), 1);
  cast_stmt<ShowStmt>(if_block->statements.at(0).get());

  auto else_block = cast_stmt<BlockStmt>(if_else->if_else.get());
  ASSERT_EQ(else_block->statements.size(), 1);
  cast_stmt<ShowStmt>(if_block->statements.at(0).get());
}

TEST(ParserTest, ParsesLoopStmt) {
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

  auto loop = cast_stmt<LoopStmt>(stmts.at(1).get());
  auto block = cast_stmt<BlockStmt>(loop->body.get());

  ASSERT_EQ(block->statements.size(), 2);

  auto assign =
      cast_stmt<VariableAssignmentStmt>(block->statements.at(0).get());
  auto place_expr = cast_expr<VariableExpr>(assign->place_expr.get());
  auto add_value_expr = cast_expr<BinaryExpr>(assign->value_expr.get());
  auto left = cast_expr<VariableExpr>(add_value_expr->lhs.get());
  auto right = cast_expr<IntLiteralExpr>(add_value_expr->rhs.get());

  ASSERT_EQ(place_expr->name, "x");
  ASSERT_EQ(left->name, "x");
  ASSERT_EQ(right->value, 1);

  ASSERT_NO_FATAL_FAILURE(cast_stmt<IfStmt>(block->statements.at(1).get()));
}

TEST(ParserTest, ParsesLoopWithCycleStmt) {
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

  auto loop = cast_stmt<LoopStmt>(stmts.at(1).get());
  auto block = cast_stmt<BlockStmt>(loop->body.get());

  ASSERT_EQ(block->statements.size(), 3);

  auto if_cycle = cast_stmt<IfStmt>(block->statements.at(1).get());

  auto if_block = cast_stmt<BlockStmt>(if_cycle->if_then.get());

  ASSERT_NO_FATAL_FAILURE(
      cast_stmt<CycleStmt>(if_block->statements.at(0).get()));
}

TEST(ParserTest, ParsesPointerTypeDecl) {
  PARSE_STMT(node, "pointer: *Int32 = 0");

  auto assign = cast_stmt<VariableDeclarationStmt>(node.get());
  auto pointer_t = cast_expr<PointerTypeExpr>(assign->type_identifier.get());
  auto type_id = cast_expr<TypeExpr>(pointer_t->base_type.get());

  ASSERT_EQ(type_id->name, "Int32");
}

TEST(ParserTest, ParsersNotExpr) {
  PARSE_STMT(node, "x = not (1 == 1)");

  auto assign = cast_stmt<VariableDeclarationStmt>(node.get());
  auto not_ = cast_expr<UnaryExpr>(assign->value.get());
  auto bin_expr = cast_expr<BinaryExpr>(not_->operand.get());

  ASSERT_NO_FATAL_FAILURE(cast_expr<IntLiteralExpr>(bin_expr->lhs.get()));
  ASSERT_NO_FATAL_FAILURE(cast_expr<IntLiteralExpr>(bin_expr->rhs.get()));
}

TEST(ParserTest, ParsersNegativeExpr) {
  PARSE_STMT(node, "x = -1");

  auto assign = cast_stmt<VariableDeclarationStmt>(node.get());
  auto negative = cast_expr<UnaryExpr>(assign->value.get());
  ASSERT_NO_FATAL_FAILURE(cast_expr<IntLiteralExpr>(negative->operand.get()));
}

TEST(ParserTest, ParsersNegativeExprFloat) {
  PARSE_STMT(node, "x = -1.0");

  auto assign = cast_stmt<VariableDeclarationStmt>(node.get());
  auto negative = cast_expr<UnaryExpr>(assign->value.get());
  ASSERT_NO_FATAL_FAILURE(cast_expr<FloatLiteralExpr>(negative->operand.get()));
}

TEST(ParserTest, ParsesAddressOfExpr) {
  PARSE_STMTS(stmts, R"(
    x = 10
    ptr = &x
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto decl_x = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());
  ASSERT_NO_FATAL_FAILURE(cast_expr<IntLiteralExpr>(decl_x->value.get()));

  auto decl_ptr = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_NO_FATAL_FAILURE(cast_expr<AddressOfExpr>(decl_ptr->value.get()));
}

TEST(ParserTest, ParsesDereferenceExpr) {
  PARSE_STMTS(stmts, R"(
    x = 10
    ptr = &x
    show ptr.*
  )");

  ASSERT_EQ(stmts.size(), 3);
  auto decl_x = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());
  ASSERT_NO_FATAL_FAILURE(cast_expr<IntLiteralExpr>(decl_x->value.get()));

  auto decl_ptr = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_NO_FATAL_FAILURE(cast_expr<AddressOfExpr>(decl_ptr->value.get()));

  auto show_stmt = cast_stmt<ShowStmt>(stmts.at(2).get());
  auto deref = cast_expr<DereferenceExpr>(show_stmt->expr.get());
  ASSERT_NO_FATAL_FAILURE(cast_expr<VariableExpr>(deref->pointer.get()));
}

TEST(ParserTest, ParsesFuncParams) {
  PARSE_FNS(fns, R"(
    func sum(a: Int32, b: Int64)
    end

    func main()
    end
  )");

  ASSERT_EQ(fns.size(), 2);

  auto sum_func = cast_stmt<FunctionDeclarationStmt>(fns.at(0).get());
  ASSERT_EQ(sum_func->parameters.size(), 2);

  auto param_a =
      cast_stmt<FunctionParameterStmt>(sum_func->parameters.at(0).get());
  ASSERT_EQ(param_a->name, "a");

  auto type_param_a = cast_expr<TypeExpr>(param_a->type_identifier.get());
  ASSERT_EQ(type_param_a->name, "Int32");

  auto param_b =
      cast_stmt<FunctionParameterStmt>(sum_func->parameters.at(1).get());
  ASSERT_EQ(param_b->name, "b");

  auto type_param_b = cast_expr<TypeExpr>(param_b->type_identifier.get());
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
  auto sum_func = cast_stmt<FunctionDeclarationStmt>(fns.at(0).get());

  auto return_type = cast_expr<TypeExpr>(sum_func->return_type.get());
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
  auto main = cast_stmt<FunctionDeclarationStmt>(fns.at(1).get());
  auto statements = cast_stmt<BlockStmt>(main->statements.get());

  ASSERT_EQ(statements->statements.size(), 1);
  auto ret = cast_stmt<ReturnStmt>(statements->statements.at(0).get());
  auto call = cast_expr<FunctionCallExpr>(ret->expr.get());

  ASSERT_EQ(call->arguments.size(), 2);

  auto a = cast_expr<IntLiteralExpr>(call->arguments.at(0).argument.get());
  auto b = cast_expr<IntLiteralExpr>(call->arguments.at(1).argument.get());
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
  auto change = cast_stmt<FunctionDeclarationStmt>(fns.at(0).get());
  auto statements = cast_stmt<BlockStmt>(change->statements.get());
  ASSERT_EQ(statements->statements.size(), 1);

  auto assign =
      cast_stmt<VariableAssignmentStmt>(statements->statements.at(0).get());

  auto place_expr = cast_expr<DereferenceExpr>(assign->place_expr.get());
  auto pointer = cast_expr<VariableExpr>(place_expr->pointer.get());
  ASSERT_EQ(pointer->name, "i");

  auto lit = cast_expr<IntLiteralExpr>(assign->value_expr.get());
  ASSERT_EQ(lit->value, 10);

  auto main = cast_stmt<FunctionDeclarationStmt>(fns.at(1).get());
  auto main_stmts = cast_stmt<BlockStmt>(main->statements.get());
  ASSERT_EQ(main_stmts->statements.size(), 3);

  auto x_decl =
      cast_stmt<VariableDeclarationStmt>(main_stmts->statements.at(0).get());
  ASSERT_EQ(x_decl->name, "x");

  auto x_lit = cast_expr<IntLiteralExpr>(x_decl->value.get());
  ASSERT_EQ(x_lit->value, 8);

  auto expr_stmt =
      cast_stmt<ExpressionStmt>(main_stmts->statements.at(1).get());
  auto change_call = cast_expr<FunctionCallExpr>(expr_stmt->expr.get());
  ASSERT_EQ(change_call->name, "change");

  ASSERT_EQ(change_call->arguments.size(), 1);

  auto arg =
      cast_expr<AddressOfExpr>(change_call->arguments.at(0).argument.get());
  auto arg_ref = cast_expr<VariableExpr>(arg->place_expr.get());

  ASSERT_EQ(arg_ref->name, "x");

  auto ret = cast_stmt<ReturnStmt>(main_stmts->statements.at(2).get());
  auto zero = cast_expr<IntLiteralExpr>(ret->expr.get());
  ASSERT_EQ(zero->value, 0);
}

TEST(ParserTest, ParsesArrayTypeExpr) {
  PARSE_FNS(fns, R"(
    func arr() -> [3]Float64 end

    func main() -> Int32
    end
  )");

  ASSERT_EQ(fns.size(), 2);
  auto arr_fn = cast_stmt<FunctionDeclarationStmt>(fns.at(0).get());

  auto ret_type = cast_expr<ArrayTypeExpr>(arr_fn->return_type.get());
  auto int_lit = cast_expr<IntLiteralExpr>(ret_type->size.get());
  ASSERT_EQ(int_lit->value, 3);

  auto base_type = cast_expr<TypeExpr>(ret_type->base_type.get());
  ASSERT_EQ(base_type->name, "Float64");
}

TEST(ParserTest, ParsesArrayLiteral) {
  PARSE_STMT(assign, R"(
      arr = [1, 2, 3]
  )");

  auto arr_decl = cast_stmt<VariableDeclarationStmt>(assign.get());
  ASSERT_EQ(arr_decl->name, "arr");

  auto array_literal = cast_expr<ArrayLiteralExpr>(arr_decl->value.get());
  ASSERT_EQ(array_literal->elements.size(), 3);

  auto a = cast_expr<IntLiteralExpr>(array_literal->elements.at(0).get());
  auto b = cast_expr<IntLiteralExpr>(array_literal->elements.at(1).get());
  auto c = cast_expr<IntLiteralExpr>(array_literal->elements.at(2).get());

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

  auto arr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(3).get());
  ASSERT_EQ(arr_decl->name, "arr");

  auto array_literal = cast_expr<ArrayLiteralExpr>(arr_decl->value.get());
  ASSERT_EQ(array_literal->elements.size(), 3);

  auto x = cast_expr<VariableExpr>(array_literal->elements.at(0).get());
  auto y = cast_expr<VariableExpr>(array_literal->elements.at(1).get());
  auto z = cast_expr<VariableExpr>(array_literal->elements.at(2).get());

  ASSERT_EQ(x->name, "x");
  ASSERT_EQ(y->name, "y");
  ASSERT_EQ(z->name, "z");
}

TEST(ParserTest, ParsesArrayLiteralFloatExpr) {
  PARSE_STMTS(stmts, R"(
      arr = [12.3, 45.6, 89.9]
  )");

  ASSERT_EQ(stmts.size(), 1);

  auto arr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());
  ASSERT_EQ(arr_decl->name, "arr");

  auto array_literal = cast_expr<ArrayLiteralExpr>(arr_decl->value.get());
  ASSERT_EQ(array_literal->elements.size(), 3);

  auto x = cast_expr<FloatLiteralExpr>(array_literal->elements.at(0).get());
  auto y = cast_expr<FloatLiteralExpr>(array_literal->elements.at(1).get());
  auto z = cast_expr<FloatLiteralExpr>(array_literal->elements.at(2).get());

  ASSERT_EQ(x->value, 12.3);
  ASSERT_EQ(y->value, 45.6);
  ASSERT_EQ(z->value, 89.9);
}

TEST(ParserTest, ParsesIndexExpr) {
  PARSE_STMTS(stmts, R"(
    arr = [1, 2, 3]
    val = arr[1]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto arr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());
  auto arr_literal = cast_expr<ArrayLiteralExpr>(arr_decl->value.get());
  ASSERT_EQ(arr_literal->elements.size(), 3);

  auto val_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  auto arr_access = cast_expr<IndexExpr>(val_decl->value.get());

  auto place_expr = cast_expr<VariableExpr>(arr_access->place_expr.get());
  ASSERT_EQ(place_expr->name, "arr");

  auto index = cast_expr<IntLiteralExpr>(arr_access->index_value.get());
  ASSERT_EQ(index->value, 1);
}

TEST(ParserTest, ParsesSliceTypeExpr) {
  PARSE_STMTS(stmts, R"(
    arr = [1, 2, 3]
    slice: []Int32 = &arr
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto slice_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_NE(slice_decl->type_identifier, nullptr);

  auto slice_type = cast_expr<SliceTypeExpr>(slice_decl->type_identifier.get());
  ASSERT_EQ(slice_type->base_type->expr_kind, ExpressionKind::Type);

  auto base_type = cast_expr<TypeExpr>(slice_type->base_type.get());
  ASSERT_EQ(base_type->name, "Int32");
}

TEST(ParserTest, ParsesSliceExpr) {
  PARSE_STMTS(stmts, R"(
    arr = [1, 2, 3]
    slice = arr[0:3]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto slice_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_EQ(slice_decl->name, "slice");

  auto slice_expr = cast_expr<SliceExpr>(slice_decl->value.get());
  ASSERT_NE(slice_expr->place_expr, nullptr);
  ASSERT_NE(slice_expr->start_expr, nullptr);
  ASSERT_NE(slice_expr->end_expr, nullptr);

  auto place = cast_expr<VariableExpr>(slice_expr->place_expr.get());
  auto start = cast_expr<IntLiteralExpr>(slice_expr->start_expr.get());
  auto end = cast_expr<IntLiteralExpr>(slice_expr->end_expr.get());

  ASSERT_EQ(place->name, "arr");
  ASSERT_EQ(start->value, 0);
  ASSERT_EQ(end->value, 3);
}

TEST(ParserTest, ParsesSliceOmittedStartExpr) {
  PARSE_STMTS(stmts, R"(
    arr = [1, 2, 3]
    slice = arr[:3]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto slice_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_EQ(slice_decl->name, "slice");

  auto slice_expr = cast_expr<SliceExpr>(slice_decl->value.get());
  ASSERT_NE(slice_expr->place_expr, nullptr);
  ASSERT_EQ(slice_expr->start_expr, nullptr);
  ASSERT_NE(slice_expr->end_expr, nullptr);

  auto place = cast_expr<VariableExpr>(slice_expr->place_expr.get());
  auto end = cast_expr<IntLiteralExpr>(slice_expr->end_expr.get());

  ASSERT_EQ(place->name, "arr");
  ASSERT_EQ(end->value, 3);
}

TEST(ParserTest, ParsesSliceOmittedEndExpr) {
  PARSE_STMTS(stmts, R"(
    arr = [1, 2, 3]
    slice = arr[1:]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto slice_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_EQ(slice_decl->name, "slice");

  auto slice_expr = cast_expr<SliceExpr>(slice_decl->value.get());
  ASSERT_NE(slice_expr->place_expr, nullptr);
  ASSERT_NE(slice_expr->start_expr, nullptr);
  ASSERT_EQ(slice_expr->end_expr, nullptr);

  auto place = cast_expr<VariableExpr>(slice_expr->place_expr.get());
  auto start = cast_expr<IntLiteralExpr>(slice_expr->start_expr.get());

  ASSERT_EQ(place->name, "arr");
  ASSERT_EQ(start->value, 1);
}

TEST(ParserTest, ParsesSliceOmittedBothExpr) {
  PARSE_STMTS(stmts, R"(
    arr = [1, 2, 3]
    slice = arr[:]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto slice_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_EQ(slice_decl->name, "slice");

  auto slice_expr = cast_expr<SliceExpr>(slice_decl->value.get());
  ASSERT_NE(slice_expr->place_expr, nullptr);
  ASSERT_EQ(slice_expr->start_expr, nullptr);
  ASSERT_EQ(slice_expr->end_expr, nullptr);

  auto place = cast_expr<VariableExpr>(slice_expr->place_expr.get());

  ASSERT_EQ(place->name, "arr");
}

TEST(ParserTest, ParsesBinaryLiteral) {
  PARSE_STMT(stmt, R"(
    num = 0b11111110
  )");

  auto num_decl = cast_stmt<VariableDeclarationStmt>(stmt.get());
  ASSERT_EQ(num_decl->value->expr_kind, ExpressionKind::IntLiteral);

  auto int_lit = cast_expr<IntLiteralExpr>(num_decl->value.get());
  ASSERT_EQ(int_lit->value, 254);
}

TEST(ParserTest, ParsesHexLiteral) {
  PARSE_STMT(stmt, R"(
    num = 0xFE
  )");

  auto num_decl = cast_stmt<VariableDeclarationStmt>(stmt.get());
  ASSERT_EQ(num_decl->value->expr_kind, ExpressionKind::IntLiteral);

  auto int_lit = cast_expr<IntLiteralExpr>(num_decl->value.get());
  ASSERT_EQ(int_lit->value, 254);
}

#include <gtest/gtest.h>

#include <boost/multiprecision/cpp_int.hpp>
using namespace boost::multiprecision::literals;
namespace bmp = boost::multiprecision;
#include <gmock/gmock.h>

#include <magic_enum/magic_enum.hpp>
using magic_enum::enum_name;

#include "ast.h"
#include "compile_error.h"
#include "node.h"
#include "types.h"

TEST(TypeCheckTest, InfersInt32FromLiteralDecl) {
  CHECK_STMT(root, "x = 12");

  auto stmt = cast_stmt<VariableDeclarationStmt>(root.get());

  ASSERT_NE(stmt->declaration_type, nullptr);
  ASSERT_EQ(stmt->declaration_type->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, InfersInt32FromLiteralRet) {
  CHECK_STMT(root, "return 12");

  auto stmt = cast_stmt<ReturnStmt>(root.get());

  ASSERT_NE(stmt->expr_type, nullptr);
  ASSERT_EQ(stmt->expr_type->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, InfersInt32FromLiteralShow) {
  CHECK_STMT(root, "show 12");

  auto stmt = cast_stmt<ShowStmt>(root.get());

  ASSERT_NE(stmt->expr_type, nullptr);
  ASSERT_EQ(stmt->expr_type->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, InfersFloat64FromLiteralDecl) {
  CHECK_STMT(root, "x = 12.123");

  auto stmt = cast_stmt<VariableDeclarationStmt>(root.get());

  ASSERT_NE(stmt->declaration_type, nullptr);
  ASSERT_EQ(stmt->declaration_type->kind(), TypeKind::Float64);
}

TEST(TypeCheckTest, ChecksFloat64FromLiteralRet) {
  CHECK_FNS(fns, R"(
  func test() -> Float64
    return 12.1234
  end

  func main() -> Int32 return 0 end
  )");

  ASSERT_EQ(fns.size(), 2);
  auto test_fn = cast_stmt<FunctionDeclarationStmt>(fns.at(0).get());
  ASSERT_EQ(test_fn->resolved_type->return_type->kind(), TypeKind::Float64);

  auto statements = cast_stmt<BlockStmt>(test_fn->statements.get());
  ASSERT_EQ(statements->statements.size(), 1);

  auto ret_stmt = cast_stmt<ReturnStmt>(statements->statements.at(0).get());
  ASSERT_EQ(ret_stmt->expr_type->kind(), TypeKind::Float64);
}

TEST(TypeCheckTest, InfersFloat64FromLiteralShow) {
  CHECK_STMT(root, "show 12.1234");

  auto stmt = cast_stmt<ShowStmt>(root.get());

  ASSERT_NE(stmt->expr_type, nullptr);
  ASSERT_EQ(stmt->expr_type->kind(), TypeKind::Float64);
}

TEST(TypeCheckTest, InfersInt64FromLiteralBinaryExpr) {
  CHECK_STMTS(stmts, "x: Int64 = 20\ny = x + 23");

  ASSERT_EQ(stmts.size(), 2);

  auto decl = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());
  ASSERT_NE(decl->declaration_type, nullptr);
  ASSERT_EQ(decl->declaration_type->kind(), TypeKind::Int64);

  auto y_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_NE(y_decl->declaration_type, nullptr);
  ASSERT_EQ(y_decl->declaration_type->kind(), TypeKind::Int64);
}

struct ExplicitTypeRecord {
  std::string code;
  TypeKind expected;
};

class CheckExplicitTypeTest
    : public testing::TestWithParam<ExplicitTypeRecord> {};

INSTANTIATE_TEST_SUITE_P(
    ChecksExplicitType, CheckExplicitTypeTest,
    testing::Values(
        ExplicitTypeRecord{.code = "x:Int8 = 12", .expected = TypeKind::Int8},
        ExplicitTypeRecord{.code = "x:Int16 = 12", .expected = TypeKind::Int16},
        ExplicitTypeRecord{.code = "x:Int32 = 12", .expected = TypeKind::Int32},
        ExplicitTypeRecord{.code = "x:Int64 = 12", .expected = TypeKind::Int64},
        ExplicitTypeRecord{.code = "x:UInt8 = 12", .expected = TypeKind::UInt8},
        ExplicitTypeRecord{.code = "x:UInt16 = 12",
                           .expected = TypeKind::UInt16},
        ExplicitTypeRecord{.code = "x:UInt32 = 12",
                           .expected = TypeKind::UInt32},
        ExplicitTypeRecord{.code = "x:UInt64 = 12",
                           .expected = TypeKind::UInt64},
        ExplicitTypeRecord{.code = "x:Float32 = 12.123",
                           .expected = TypeKind::Float32},
        ExplicitTypeRecord{.code = "x:Float64 = 12.123",
                           .expected = TypeKind::Float64}),
    ([](const testing::TestParamInfo<ExplicitTypeRecord>& info) -> std::string {
      return std::string(enum_name(info.param.expected));
    }));

TEST_P(CheckExplicitTypeTest, ChecksExplicitType) {
  CHECK_STMT(root, GetParam().code);

  auto stmt = cast_stmt<VariableDeclarationStmt>(root.get());

  ASSERT_NE(stmt->declaration_type, nullptr);
  ASSERT_EQ(stmt->declaration_type->kind(), GetParam().expected);
}

void test_bool_bin_expr(const std::string& code) {
  CHECK_STMT(stmt, code);

  auto decl = cast_stmt<VariableDeclarationStmt>(stmt.get());
  ASSERT_NE(decl->declaration_type, nullptr);

  ASSERT_EQ(decl->declaration_type->kind(), TypeKind::Bool);

  auto bin = cast_expr<BinaryExpr>(decl->value.get());

  ASSERT_NE(bin->operand_type, nullptr);
  EXPECT_EQ(bin->operand_type->kind(), TypeKind::Int32);

  ASSERT_NE(bin->resolved_type, nullptr);
  EXPECT_EQ(bin->resolved_type->kind(), TypeKind::Bool);

  auto left = cast_expr<IntLiteralExpr>(bin->lhs.get());
  ASSERT_NE(left->resolved_type, nullptr);
  EXPECT_EQ(left->resolved_type->kind(), TypeKind::Int32);

  auto right = cast_expr<IntLiteralExpr>(bin->rhs.get());
  ASSERT_NE(right->resolved_type, nullptr);
  EXPECT_EQ(right->resolved_type->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, InfersBoolFromLiteralBinaryExpr) {
  test_bool_bin_expr("x = 0 == 3");
}

TEST(TypeCheckTest, ChecksBoolFromLiteralBinaryExpr) {
  test_bool_bin_expr("x: Bool = 0 == 3");
}

TEST(TypeCheckTest, InfersLiteralAgainstConcrete) {
  CHECK_STMTS(stmts, R"(
    x: Int64 = 10
    y = x + 3
  )");

  ASSERT_EQ(stmts.size(), 2);

  auto y_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());

  ASSERT_NE(y_decl->declaration_type, nullptr);
  ASSERT_EQ(y_decl->declaration_type->kind(), TypeKind::Int64);

  auto bin = cast_expr<BinaryExpr>(y_decl->value.get());

  auto left = cast_expr<VariableExpr>(bin->lhs.get());
  auto right = cast_expr<IntLiteralExpr>(bin->rhs.get());

  ASSERT_NE(left->resolved_type, nullptr);
  EXPECT_EQ(left->resolved_type->kind(), TypeKind::Int64);

  ASSERT_NE(right->resolved_type, nullptr);
  EXPECT_EQ(right->resolved_type->kind(), TypeKind::Int64);
}

TEST(TypeCheckTest, InfersLiteralAgainstConcreteBoolOp) {
  CHECK_STMTS(stmts, R"(
    x: Int64 = 10
    y = x > 3
  )");

  ASSERT_EQ(stmts.size(), 2);

  auto y_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());

  ASSERT_NE(y_decl->declaration_type, nullptr);
  ASSERT_EQ(y_decl->declaration_type->kind(), TypeKind::Bool);

  auto bin = cast_expr<BinaryExpr>(y_decl->value.get());

  auto left = cast_expr<VariableExpr>(bin->lhs.get());
  auto right = cast_expr<IntLiteralExpr>(bin->rhs.get());

  ASSERT_NE(left->resolved_type, nullptr);
  EXPECT_EQ(left->resolved_type->kind(), TypeKind::Int64);

  ASSERT_NE(right->resolved_type, nullptr);
  EXPECT_EQ(right->resolved_type->kind(), TypeKind::Int64);
}

struct IntRange {
  TypeKind int_type;
  std::string value;
  bool success;
};

class CheckIntFitsTest : public testing::TestWithParam<IntRange> {};

INSTANTIATE_TEST_SUITE_P(
    CheckIntFits, CheckIntFitsTest,
    testing::Values(
        IntRange{.int_type = TypeKind::Int8, .value = "127", .success = true},
        IntRange{.int_type = TypeKind::Int8, .value = "200", .success = false},
        IntRange{
            .int_type = TypeKind::Int16, .value = "32767", .success = true},
        IntRange{
            .int_type = TypeKind::Int16, .value = "50000", .success = false},
        IntRange{.int_type = TypeKind::Int32,
                 .value = "2147483647",
                 .success = true},
        IntRange{.int_type = TypeKind::Int32,
                 .value = "2147483999",
                 .success = false},
        IntRange{.int_type = TypeKind::Int64,
                 .value = "9223372036854775807",
                 .success = true},
        IntRange{.int_type = TypeKind::Int64,
                 .value = "9223372036854775999",
                 .success = false},

        IntRange{.int_type = TypeKind::UInt8, .value = "255", .success = true},
        IntRange{.int_type = TypeKind::UInt8, .value = "300", .success = false},
        IntRange{
            .int_type = TypeKind::UInt16, .value = "65535", .success = true},
        IntRange{
            .int_type = TypeKind::UInt16, .value = "70000", .success = false},
        IntRange{.int_type = TypeKind::UInt32,
                 .value = "4294967295",
                 .success = true},
        IntRange{.int_type = TypeKind::UInt32,
                 .value = "5294967295",
                 .success = false},
        IntRange{.int_type = TypeKind::UInt64,
                 .value = "18446744073709551615",
                 .success = true},
        IntRange{.int_type = TypeKind::UInt64,
                 .value = "18446744073709999999",
                 .success = false}),

    ([](const testing::TestParamInfo<IntRange>& info) -> std::string {
      return std::string(enum_name(info.param.int_type)) + "_" +
             info.param.value;
    }));

TEST_P(CheckIntFitsTest, CheckSizedIntFits) {
  auto param = GetParam();
  auto stmt_code = std::format("x: {} = {}", param.int_type, param.value);
  using ::testing::HasSubstr;
  using ::testing::Not;

  try {
    CHECK_STMT(root, stmt_code);
    if (!param.success) FAIL() << "Expected out of range to throw";
  } catch (TypeError& e) {
    if (param.success) FAIL() << "Did not expect to throw. Error: " << e.what();

    ASSERT_THAT(e.what(), HasSubstr("cannot fit"));
  }
}

TEST(TypeCheckTest, ThrowsWhenVariableOutOfScope) {
  using ::testing::HasSubstr;
  using ::testing::Not;

  try {
    CHECK_STMTS(stmts, R"(
      x: Int64 = 10

      if x > 5
        y = x + 2
      end

      show y
    )");
    ASSERT_TRUE(false);
  } catch (TypeError& e) {
    ASSERT_THAT(e.what(), HasSubstr("Usage of undefined variable \"y\""));
  }
}

TEST(TypeCheckTest, ThrowsWhenCycleOutsideLoop) {
  using ::testing::HasSubstr;
  using ::testing::Not;

  try {
    CHECK_STMTS(stmts, R"(
      cycle
    )");
  } catch (TypeError& e) {
    ASSERT_THAT(e.what(),
                HasSubstr("Cycle statement cannot appear outside a loop"));
  }
}

TEST(TypeCheckTest, ThrowsWhenBreakOutsideLoop) {
  using ::testing::HasSubstr;
  using ::testing::Not;

  try {
    CHECK_STMTS(stmts, R"(
      break
    )");
  } catch (TypeError& e) {
    ASSERT_THAT(e.what(),
                HasSubstr("Break statement cannot appear outside a loop"));
  }
}

TEST(TypeCheckTest, InfersBoolFromNotUnary) {
  CHECK_STMT(node, R"(
    y = not (1 == 2)
  )");

  auto y_decl = cast_stmt<VariableDeclarationStmt>(node.get());

  ASSERT_NE(y_decl->declaration_type, nullptr);
  ASSERT_EQ(y_decl->declaration_type->kind(), TypeKind::Bool);

  auto unary = cast_expr<UnaryExpr>(y_decl->value.get());
  ASSERT_EQ(unary->resolved_type->kind(), TypeKind::Bool);

  auto bin = cast_expr<BinaryExpr>(unary->operand.get());
  auto left = cast_expr<IntLiteralExpr>(bin->lhs.get());
  auto right = cast_expr<IntLiteralExpr>(bin->rhs.get());

  ASSERT_NE(left->resolved_type, nullptr);
  EXPECT_EQ(left->resolved_type->kind(), TypeKind::Int32);

  ASSERT_NE(right->resolved_type, nullptr);
  EXPECT_EQ(right->resolved_type->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, InfersInt32FromNegativeLiteral) {
  CHECK_STMT(node, "y = -100");

  auto y_decl = cast_stmt<VariableDeclarationStmt>(node.get());

  ASSERT_NE(y_decl->declaration_type, nullptr);
  ASSERT_EQ(y_decl->declaration_type->kind(), TypeKind::Int32);

  auto unary = cast_expr<UnaryExpr>(y_decl->value.get());
  ASSERT_EQ(unary->resolved_type->kind(), TypeKind::Int32);

  auto operand = cast_expr<IntLiteralExpr>(unary->operand.get());
  ASSERT_NE(operand->resolved_type, nullptr);
  EXPECT_EQ(operand->resolved_type->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, InfersFloat64FromNegativeLiteral) {
  CHECK_STMT(node, "y = -100.0");

  auto y_decl = cast_stmt<VariableDeclarationStmt>(node.get());

  ASSERT_NE(y_decl->declaration_type, nullptr);
  ASSERT_EQ(y_decl->declaration_type->kind(), TypeKind::Float64);

  auto unary = cast_expr<UnaryExpr>(y_decl->value.get());
  ASSERT_EQ(unary->resolved_type->kind(), TypeKind::Float64);

  auto operand = cast_expr<FloatLiteralExpr>(unary->operand.get());
  ASSERT_NE(operand->resolved_type, nullptr);
  EXPECT_EQ(operand->resolved_type->kind(), TypeKind::Float64);
}

TEST(TypeCheckTest, ChecksPointerFromAddressUnary) {
  CHECK_STMTS(stmts, R"(
    x = 10
    ptr: *Int32 = &x
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto x_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());
  ASSERT_NE(x_decl->declaration_type, nullptr);
  ASSERT_EQ(x_decl->declaration_type->kind(), TypeKind::Int32);

  auto ptr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_NE(ptr_decl->declaration_type, nullptr);
  ASSERT_EQ(ptr_decl->declaration_type->kind(), TypeKind::Pointer);

  auto ptr_decl_type = cast<PointerType>(ptr_decl->declaration_type);
  ASSERT_EQ(ptr_decl_type->base->kind(), TypeKind::Int32);

  auto addr_of = cast_expr<AddressOfExpr>(ptr_decl->value.get());
  ASSERT_EQ(addr_of->resolved_type->kind(), TypeKind::Pointer);

  auto addr_of_type = cast<PointerType>(addr_of->resolved_type);
  ASSERT_EQ(addr_of_type->base->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, InfersPointerFromAddressUnary) {
  CHECK_STMTS(stmts, R"(
    x = 10
    ptr = &x
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto x_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());
  ASSERT_NE(x_decl->declaration_type, nullptr);
  ASSERT_EQ(x_decl->declaration_type->kind(), TypeKind::Int32);

  auto ptr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_NE(ptr_decl->declaration_type, nullptr);
  ASSERT_EQ(ptr_decl->declaration_type->kind(), TypeKind::Pointer);

  auto ptr_decl_type = cast<PointerType>(ptr_decl->declaration_type);
  ASSERT_EQ(ptr_decl_type->base->kind(), TypeKind::Int32);

  auto addr_of = cast_expr<AddressOfExpr>(ptr_decl->value.get());
  ASSERT_EQ(addr_of->resolved_type->kind(), TypeKind::Pointer);

  auto addr_of_type = cast<PointerType>(addr_of->resolved_type);
  ASSERT_EQ(addr_of_type->base->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, ChecksSliceFromAddressUnary) {
  CHECK_STMTS(stmts, R"(
    x = [1, 2, 3]
    slice: []Int32 = &x
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto x_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());
  ASSERT_NE(x_decl->declaration_type, nullptr);
  ASSERT_EQ(x_decl->declaration_type->kind(), TypeKind::Array);

  auto slice_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_NE(slice_decl->declaration_type, nullptr);
  ASSERT_EQ(slice_decl->declaration_type->kind(), TypeKind::Slice);

  auto slice_decl_type = cast<SliceType>(slice_decl->declaration_type);
  ASSERT_EQ(slice_decl_type->base->kind(), TypeKind::Int32);

  auto addr_of = cast_expr<AddressOfExpr>(slice_decl->value.get());
  ASSERT_EQ(addr_of->resolved_type->kind(), TypeKind::Slice);

  auto addr_of_type = cast<SliceType>(addr_of->resolved_type);
  ASSERT_EQ(addr_of_type->base->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, InfersSliceFromAddressUnary) {
  CHECK_STMTS(stmts, R"(
    x = [1, 2, 3]
    slice = &x
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto x_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());
  ASSERT_NE(x_decl->declaration_type, nullptr);
  ASSERT_EQ(x_decl->declaration_type->kind(), TypeKind::Array);

  auto slice_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_NE(slice_decl->declaration_type, nullptr);
  ASSERT_EQ(slice_decl->declaration_type->kind(), TypeKind::Slice);

  auto slice_decl_type = cast<SliceType>(slice_decl->declaration_type);
  ASSERT_EQ(slice_decl_type->base->kind(), TypeKind::Int32);

  auto addr_of = cast_expr<AddressOfExpr>(slice_decl->value.get());
  ASSERT_EQ(addr_of->resolved_type->kind(), TypeKind::Slice);

  auto addr_of_type = cast<SliceType>(addr_of->resolved_type);
  ASSERT_EQ(addr_of_type->base->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, InfersPointerToPointer) {
  CHECK_STMTS(stmts, R"(
    x = 10
    p_x = &x
    p_p_x = &p_x
    return p_p_x.*.*
  )");

  ASSERT_EQ(stmts.size(), 4);
  auto x_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());
  ASSERT_NE(x_decl->declaration_type, nullptr);
  ASSERT_EQ(x_decl->declaration_type->kind(), TypeKind::Int32);

  auto ptr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_NE(ptr_decl->declaration_type, nullptr);
  ASSERT_EQ(ptr_decl->declaration_type->kind(), TypeKind::Pointer);

  auto ptr_decl_type = cast<PointerType>(ptr_decl->declaration_type);
  ASSERT_EQ(ptr_decl_type->base->kind(), TypeKind::Int32);

  auto ptr_ptr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(2).get());
  ASSERT_NE(ptr_ptr_decl->declaration_type, nullptr);
  ASSERT_EQ(ptr_ptr_decl->declaration_type->kind(), TypeKind::Pointer);

  auto ptr_ptr_decl_type = cast<PointerType>(ptr_ptr_decl->declaration_type);
  ASSERT_EQ(ptr_ptr_decl_type->base->kind(), TypeKind::Pointer);

  auto inner_pointer = cast<PointerType>(ptr_ptr_decl_type->base);
  ASSERT_EQ(inner_pointer->base->kind(), TypeKind::Int32);

  auto ret_stmt = cast_stmt<ReturnStmt>(stmts.at(3).get());
  ASSERT_NE(ret_stmt->expr_type, nullptr);
  ASSERT_EQ(ret_stmt->expr_type->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, ChecksPointerToPointer) {
  CHECK_STMTS(stmts, R"(
    x: Int32 = 10
    p_x: *Int32 = &x
    p_p_x: **Int32 = &p_x
    return p_p_x.*.*
  )");

  ASSERT_EQ(stmts.size(), 4);
  auto x_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());
  ASSERT_NE(x_decl->declaration_type, nullptr);
  ASSERT_EQ(x_decl->declaration_type->kind(), TypeKind::Int32);

  auto ptr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_NE(ptr_decl->declaration_type, nullptr);
  ASSERT_EQ(ptr_decl->declaration_type->kind(), TypeKind::Pointer);

  auto ptr_decl_type = cast<PointerType>(ptr_decl->declaration_type);
  ASSERT_EQ(ptr_decl_type->base->kind(), TypeKind::Int32);

  auto ptr_ptr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(2).get());
  ASSERT_NE(ptr_ptr_decl->declaration_type, nullptr);
  ASSERT_EQ(ptr_ptr_decl->declaration_type->kind(), TypeKind::Pointer);

  auto ptr_ptr_decl_type = cast<PointerType>(ptr_ptr_decl->declaration_type);
  ASSERT_EQ(ptr_ptr_decl_type->base->kind(), TypeKind::Pointer);

  auto inner_pointer = cast<PointerType>(ptr_ptr_decl_type->base);
  ASSERT_EQ(inner_pointer->base->kind(), TypeKind::Int32);

  auto ret_stmt = cast_stmt<ReturnStmt>(stmts.at(3).get());
  ASSERT_NE(ret_stmt->expr_type, nullptr);
  ASSERT_EQ(ret_stmt->expr_type->kind(), TypeKind::Int32);
}
TEST(TypeCheckTest, ThrowsOnNonPointerFromAddressUnary) {
  using ::testing::HasSubstr;
  using ::testing::Not;

  try {
    CHECK_STMTS(stmts, R"(
      x = 10
      ptr: Int32 = &x
    )");
    ASSERT_TRUE(false);
  } catch (TypeError& e) {
    ASSERT_THAT(e.what(),
                HasSubstr("Address of operator '&' returns a pointer or slice, "
                          "where Int32 was expected"));
  }
}

TEST(TypeCheckTest, ThrowsOnAddressOfValueExpr) {
  CHECK_STMT_THROWS(stmts, R"(ptr: *Int32 = &10)", TypeError&,
                    "Cannot use address of operator '&' on value expression: "
                    "IntLiteral");
}

TEST(TypeCheckTest, ThrowsOnNonSliceArrayRef) {
  CHECK_STMT_THROWS(stmts, R"(
    arr = [1, 2, 3]
    ptr: *Int32 = &arr
  )",
                    TypeError&,
                    "Expected place expression to have type Int32. Got Array");
}

TEST(TypeCheckTest, ThrowsOnAddressOfInferValueExpr) {
  CHECK_STMTS_THROWS(stmts, R"(ptr = &10)", TypeError&,
                     "Cannot use address of operator '&' on value expression: "
                     "IntLiteral");
}

TEST(TypeCheckTest, ThrowsOnAddressOfWrongPlaceExprType) {
  CHECK_STMTS_THROWS(stmts, R"(
      x: Int16 = 1
      ptr: *Int32 = &x)",
                     TypeError&,
                     "Expected place expression to have type Int32. Got Int16");
}

TEST(TypeCheckTest, InfersInt32FromDeref) {
  CHECK_STMTS(stmts, R"(
    x = 10
    ptr = &x
    y = ptr.*
  )");

  ASSERT_EQ(stmts.size(), 3);

  auto y_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(2).get());
  auto deref = cast_expr<DereferenceExpr>(y_decl->value.get());

  ASSERT_EQ(deref->resolved_type->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, CreatesArrayType) {
  CHECK_FNS(fns, R"(
    func arr() -> [3]Float64 end
    func main() -> Int32 return 0 end
  )");

  ASSERT_EQ(fns.size(), 2);

  auto arr_fn = cast_stmt<FunctionDeclarationStmt>(fns.at(0).get());
  auto func_type = arr_fn->resolved_type;
  auto ret_type = func_type->return_type;

  auto arr_type = cast<ArrayType>(ret_type);
  ASSERT_EQ(arr_type->size, 3);
  ASSERT_EQ(arr_type->base->kind(), TypeKind::Float64);
}

TEST(TypeCheckTest, InfersArrayIntLiteral) {
  CHECK_STMT(stmt, R"(
    array = [1, 2, 3]
  )");

  auto arr_decl = cast_stmt<VariableDeclarationStmt>(stmt.get());
  auto arr_type = cast<ArrayType>(arr_decl->declaration_type);
  ASSERT_EQ(arr_type->size, 3);
  ASSERT_EQ(arr_type->base->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, InfersArrayElement) {
  CHECK_STMTS(stmts, R"(
    array = [1, 2, 3]
    elem = array[1]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto elem_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_EQ(elem_decl->declaration_type->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, ChecksArrayElement) {
  CHECK_STMTS(stmts, R"(
    array = [1.0, 2.0, 3.0]
    elem: Float64 = array[1]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto elem_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_EQ(elem_decl->declaration_type->kind(), TypeKind::Float64);
}

TEST(TypeCheckTest, InfersArrayFloatLiteral) {
  CHECK_STMT(stmt, R"(
    array = [1.1, 2.2, 3.3]
  )");

  auto arr_decl = cast_stmt<VariableDeclarationStmt>(stmt.get());
  auto arr_type = cast<ArrayType>(arr_decl->declaration_type);
  ASSERT_EQ(arr_type->size, 3);
  ASSERT_EQ(arr_type->base->kind(), TypeKind::Float64);
}

TEST(TypeCheckTest, InfersArrayFloatMixedLiteral) {
  CHECK_STMT(stmt, R"(
    array = [1, 2, 3.3]
  )");

  auto arr_decl = cast_stmt<VariableDeclarationStmt>(stmt.get());
  auto arr_type = cast<ArrayType>(arr_decl->declaration_type);
  ASSERT_EQ(arr_type->size, 3);
  ASSERT_EQ(arr_type->base->kind(), TypeKind::Float64);
}

TEST(TypeCheckTest, InfersArrayInt8) {
  CHECK_STMTS(stmts, R"(
    x: Int8 = 1
    array = [x, 2, 3]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto arr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  auto arr_type = cast<ArrayType>(arr_decl->declaration_type);
  ASSERT_EQ(arr_type->size, 3);
  ASSERT_EQ(arr_type->base->kind(), TypeKind::Int8);
}

TEST(TypeCheckTest, InfersArrayInt16) {
  CHECK_STMTS(stmts, R"(
    x: Int16 = 1
    array = [x, 2, 3]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto arr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  auto arr_type = cast<ArrayType>(arr_decl->declaration_type);
  ASSERT_EQ(arr_type->size, 3);
  ASSERT_EQ(arr_type->base->kind(), TypeKind::Int16);
}

TEST(TypeCheckTest, InfersArrayInt32) {
  CHECK_STMTS(stmts, R"(
    x: Int32 = 1
    array = [x, 2, 3]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto arr_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  auto arr_type = cast<ArrayType>(arr_decl->declaration_type);
  ASSERT_EQ(arr_type->size, 3);
  ASSERT_EQ(arr_type->base->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, ChecksArrayLiteralInt32) {
  CHECK_STMT(stmt, R"(
    array: [3]Int32 = [1, 2, 3]
  )");

  auto arr_decl = cast_stmt<VariableDeclarationStmt>(stmt.get());
  auto arr_type = cast<ArrayType>(arr_decl->declaration_type);
  ASSERT_EQ(arr_type->size, 3);
  ASSERT_EQ(arr_type->base->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, ChecksArrayLiteralInt8) {
  CHECK_STMT(stmt, R"(
    array: [3]Int8 = [1, 2, 3]
  )");

  auto arr_decl = cast_stmt<VariableDeclarationStmt>(stmt.get());
  auto arr_type = cast<ArrayType>(arr_decl->declaration_type);
  ASSERT_EQ(arr_type->size, 3);
  ASSERT_EQ(arr_type->base->kind(), TypeKind::Int8);
}

TEST(TypeCheckTest, ChecksInt32FromDeref) {
  CHECK_STMTS(stmts, R"(
    x = 10
    ptr = &x
    y: Int32 = ptr.*
  )");

  ASSERT_EQ(stmts.size(), 3);

  auto y_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(2).get());
  auto deref = cast_expr<DereferenceExpr>(y_decl->value.get());

  ASSERT_EQ(deref->resolved_type->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, InfersSliceExprWithIntLiterals) {
  CHECK_STMTS(stmts, R"(
    array = [1, 2, 3, 4, 5, 6]
    slice = array[3:6]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto arr = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());

  ASSERT_EQ(arr->declaration_type->kind(), TypeKind::Array);
  auto slice_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_EQ(slice_decl->declaration_type->kind(), TypeKind::Slice);

  auto slice_type = cast<SliceType>(slice_decl->declaration_type);
  ASSERT_EQ(slice_type->base->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, ChecksSliceExprWithIntLiterals) {
  CHECK_STMTS(stmts, R"(
    array = [1, 2, 3, 4, 5, 6]
    slice: []Int32 = array[3:6]
  )");

  ASSERT_EQ(stmts.size(), 2);
  auto arr = cast_stmt<VariableDeclarationStmt>(stmts.at(0).get());

  ASSERT_EQ(arr->declaration_type->kind(), TypeKind::Array);
  auto slice_decl = cast_stmt<VariableDeclarationStmt>(stmts.at(1).get());
  ASSERT_EQ(slice_decl->declaration_type->kind(), TypeKind::Slice);

  auto slice_type = cast<SliceType>(slice_decl->declaration_type);
  ASSERT_EQ(slice_type->base->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, CanAccessParamsInFuncBody) {
  CHECK_FNS(fns, R"(
    func sum(a: Int32, b: Int32)
      set a = b
    end

    func main()
    end
  )");

  ASSERT_EQ(fns.size(), 2);
  auto sum_func = cast_stmt<FunctionDeclarationStmt>(fns.at(0).get());
  ASSERT_EQ(sum_func->parameters.size(), 2);

  auto param_a =
      cast_stmt<FunctionParameterStmt>(sum_func->parameters.at(0).get());
  auto type_a = param_a->type;
  ASSERT_EQ(type_a->kind(), TypeKind::Int32);

  auto param_b =
      cast_stmt<FunctionParameterStmt>(sum_func->parameters.at(1).get());
  auto type_b = param_b->type;
  ASSERT_EQ(type_b->kind(), TypeKind::Int32);
}

TEST(TypeCheckTest, ChecksFuncArguments) {
  CHECK_FNS(fns, R"(
    func sum(a: Int32, b: Int32) -> Int32
      set a = b
    end

    func main() -> Int32
      return sum(1, 2)
    end
  )");

  ASSERT_EQ(fns.size(), 2);
  auto sum_func = cast_stmt<FunctionDeclarationStmt>(fns.at(0).get());
  ASSERT_EQ(sum_func->parameters.size(), 2);

  auto sum_func_type = sum_func->resolved_type;
  ASSERT_EQ(sum_func_type->return_type->kind(), TypeKind::Int32);

  auto params = sum_func_type->parameters;
  ASSERT_EQ(params.size(), 2);
  ASSERT_EQ(params[0]->kind(), TypeKind::Int32);
  ASSERT_EQ(params[1]->kind(), TypeKind::Int32);

  auto call_expr = cast_expr<FunctionCallExpr>(
      cast_stmt<ReturnStmt>(
          cast_stmt<BlockStmt>(
              cast_stmt<FunctionDeclarationStmt>(fns.at(1).get())
                  ->statements.get())
              ->statements.at(0)
              .get())
          ->expr.get());

  ASSERT_EQ(call_expr->arguments.size(), sum_func_type->parameters.size());

  auto arg_a =
      cast_expr<IntLiteralExpr>(call_expr->arguments.at(0).argument.get());
  ASSERT_EQ(arg_a->resolved_type, sum_func_type->parameters[0]);

  auto arg_b =
      cast_expr<IntLiteralExpr>(call_expr->arguments.at(1).argument.get());
  ASSERT_EQ(arg_b->resolved_type, sum_func_type->parameters[1]);
}

TEST(TypeCheckTest, ThrowsOnValueExprInAssignment) {
  using ::testing::HasSubstr;
  using ::testing::Not;

  try {
    CHECK_STMTS(stmts, R"(
      set 1 = 2
    )");
    ASSERT_TRUE(false);
  } catch (TypeError& e) {
    ASSERT_THAT(e.what(),
                HasSubstr("Cannot assign to value expression: IntLiteral"));
  }
}

TEST(TypeCheckTest, ThrowsOnWrongParamType) {
  using ::testing::HasSubstr;
  using ::testing::Not;

  try {
    CHECK_FNS(fns, R"(
      func sum(a: Int32, b: Int32) -> Int32
        return 22
      end

      func main() -> Int32
        return sum(1, 3.3)
      end
    )");
    ASSERT_TRUE(false);
  } catch (TypeError& e) {
    ASSERT_THAT(
        e.what(),
        HasSubstr("Float literal (3.3) cannot be converted to type Int32"));
  }
}

TEST(TypeCheckTest, ThrowsOnAssignIncorrectlySizedArrayLiteral) {
  CHECK_STMTS_THROWS(
      stmts, R"(
    array = [1, 2, 3, 4]
    set array = [8, 9, 10]
  )",
      TypeError&, "Target variable is [4]Int32, array literal value is size 3");
}

TEST(TypeCheckTest, ThrowsOnAccessOutOfRange){
    CHECK_STMTS_THROWS(stmts, R"(
    array = [1, 2, 3, 4]
    elem = array[5]
  )",
                       TypeError&,
                       "Array size is 4, attempted to index outside that range "
                       "with literal 5")}

TEST(TypeCheckTest, ThrowsOnCheckAccessOutOfRange){
    CHECK_STMTS_THROWS(stmts, R"(
    array = [1, 2, 3, 4]
    elem: Int32 = array[5]
  )",
                       TypeError&,
                       "Array size is 4, attempted to index outside that range "
                       "with literal 5")}

TEST(TypeCheckTest, ThrowsOnNegativeAssignToUnsigned) {
  CHECK_STMTS_THROWS(
      stmts, R"(
    val: UInt64 = -1
  )",
      TypeError&, "You can't assign a negative number to unsigned type UInt64");
}

TEST(TypeCheckTest, ThrowsOnSliceEndOutOfRangeArray) {
  CHECK_STMTS_THROWS(stmts, R"(
    array = [1, 2, 3]
    slice = array[0:4]
  )",
                     TypeError&,
                     "Array size is 3, attempted to slice outside that range "
                     "with end value 4");
}

TEST(TypeCheckTest, ThrowsOnSliceStartOutOfRangeArray) {
  CHECK_STMTS_THROWS(stmts, R"(
    array = [1, 2, 3]
    slice = array[5:6]
  )",
                     TypeError&,
                     "Array size is 3, attempted to slice outside that range "
                     "with start value 5");
}

TEST(TypeCheckTest, ThrowsOnSliceStartGtEnd) {
  CHECK_STMTS_THROWS(stmts, R"(
    array = [1, 2, 3]
    slice = array[2:1]
  )",
                     TypeError&, "Invalid slice indices: [2 > 1]");
}

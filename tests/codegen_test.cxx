#include <gtest/gtest.h>
#include <llvm/ExecutionEngine/ExecutionEngine.h>
#include <llvm/ExecutionEngine/GenericValue.h>
#include <llvm/ExecutionEngine/MCJIT.h>
#include <llvm/IR/PatternMatch.h>
#include <llvm/Support/TargetSelect.h>

#include "codegen/code_generation_visitor.h"
#include "lexer.h"
#include "parser.h"
#include "type_check_visitor.h"

auto codegen(const std::string& program) -> std::unique_ptr<CodegenVisitor> {
  auto tokens = Lexer("test.b", program).tokenise();
  auto root = Parser(tokens).parse_top_level();

  auto context = Context("test.b", program);
  auto type_checker = TypeCheckVisitor(&context);
  type_checker.visit_statement(root.get());

  auto codegen = std::make_unique<CodegenVisitor>(&context);
  codegen->visit(root.get());

  if (llvm::verifyModule(*codegen->llvm_module, &llvm::errs()))
    throw std::runtime_error("LLVM IR errors detected. See output");

  return codegen;
};

auto run(const std::string& program, int64_t& out_result) -> void {
  llvm::InitializeNativeTarget();
  llvm::InitializeNativeTargetAsmPrinter();
  llvm::InitializeNativeTargetAsmParser();

  std::unique_ptr<CodegenVisitor> gen;
  ASSERT_NO_THROW(gen = codegen(program));

  std::string error;
  llvm::EngineBuilder builder(std::move(gen->llvm_module));
  builder.setErrorStr(&error);

  llvm::ExecutionEngine* engine = builder.create();
  ASSERT_NE(engine, nullptr) << "EngineBuilder error: " << error;

  auto* func = engine->FindFunctionNamed("main");
  engine->finalizeObject();

  auto addr = engine->getFunctionAddress("main");

  // I can't call runFunction without tripping an LLVM bug. Just do it manually
  // I guess.
  auto* ret_type = func->getReturnType();
  ASSERT_EQ(ret_type->getIntegerBitWidth(), 32);

  // NOLINTNEXTLINE(performance-no-int-to-ptr)
  int32_t result = reinterpret_cast<int32_t (*)()>(addr)();
  out_result = result;
}

#define RUN(OUTPUT_NAME, PROGRAM) \
  int64_t OUTPUT_NAME = 0;        \
  run(PROGRAM, OUTPUT_NAME);

/// captures stdout
#define RUN_OUTPUT(OUTPUT_NAME, STDOUT_NAME, PROGRAM) \
  ::testing::internal::CaptureStdout();               \
  int64_t OUTPUT_NAME = 0;                            \
  run(PROGRAM, OUTPUT_NAME);                          \
  std::string STDOUT_NAME = ::testing::internal::GetCapturedStdout();

TEST(CodegenTest, GeneratesSimpleFunction) {
  auto program = R"(
    func main() -> Int32
      return 1
    end
  )";

  auto gen = codegen(program);
  auto func = gen->llvm_module->getFunction("main");
  ASSERT_TRUE(func->getReturnType()->isIntegerTy(32));
}

TEST(CodegenTest, GeneratesVariableDeclaration) {
  auto program = R"(
    func main() -> Int32
      x = 10

      show x
      return x
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 10);
}

TEST(CodegenTest, GeneratesVariableAssignmentSwap) {
  auto program = R"(
    func main() -> Int32
      x = 123
      y = 456
      set x = y

      return x
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 456);
}

TEST(CodegenTest, GeneratesIfStatement) {
  auto program = R"(
    func main() -> Int32
      if 2 == 2
        return 8
      end

      return 1
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 8);
}

TEST(CodegenTest, GeneratesElseIfStatement) {
  auto program = R"(
    func main() -> Int32
      x = 5
  
      if x > 5
        return 1 
      elseif x < 5
        return 2 
      else
        return 3 
      end
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 3);
}

TEST(CodegenTest, GeneratesLoopWithBreak) {
  auto program = R"(
    func main() -> Int32
      x = 1

      loop 
        set x = x + 1 
        if x == 5 break end
      end

      return x
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 5);
}

TEST(CodegenTest, GeneratesLoopWithCycle) {
  auto program = R"(
    func main() -> Int32
      x = 1
    
      loop 
        set x = x + 1
        if x == 5 cycle end
        if x >= 5 break end
      end
    
      return x
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 6);
}

TEST(CodegenTest, GeneratesNestedLoop) {
  auto program = R"(
    func main() -> Int32
      x = 1
      y = 1

      loop 
        set x = x + 1
        if x >= 5 break end

        loop 
          set y = y + 1
          if x == y break end
        end
      end

      return y + x
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 9);
}

TEST(CodegenTest, GeneratesNegativeReturn) {
  auto program = R"(
    func main() -> Int32
      return -100
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, -100);
}

TEST(CodegenTest, GeneratesNotExpr) {
  auto program = R"(
    func main() -> Int32
      if not (1 == 2)
        return 10
      else
        return 20
      end

      return 1
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 10);
}

TEST(CodegenTest, GeneratesPointerReturn) {
  auto program = R"(
    func main() -> Int32
      x = 10
      ptr = &x

      return ptr.*
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 10);
}

TEST(CodegenTest, GeneratesPointerUpdate) {
  auto program = R"(
    func main() -> Int32
      x = 10
      ptr = &x

      set x = 20

      return ptr.*
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 20);
}

TEST(CodegenTest, GeneratesPointerWrite) {
  auto program = R"(
    func main() -> Int32
      x = 10
      ptr = &x

      set ptr.* = 20
      return x
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 20);
}

TEST(CodegenTest, GeneratesMultipleFunctions) {
  auto program = R"(
    func a() -> Int32
      return 1
    end
    
    func b() -> Int32
      return 2
    end
    
    func main() -> Int32
      return a() + b() + 3
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 6);
}

TEST(CodegenTest, GeneratesCallWithArgs) {
  auto program = R"(
    func sum(a: Int32, b: Int32) -> Int32
      return a + b
    end
    
    func main() -> Int32
      return sum(1, 2)
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 3);
}

TEST(CodegenTest, MutatesPointerFromArgs) {
  auto program = R"(
    func square(input: *Int32) -> Int32
      set input.* = input.* * input.*
      return input.*
    end
    
    func main() -> Int32
      x = 8
      _ = square(&x)
      return x
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 64);
}

TEST(CodegenTest, MixedTypeArgs) {
  auto program = R"(
    func square(input: *Int32) -> Int32
      set input.* = input.* * input.*
      return input.*
    end
    
    func main() -> Int32
      x = 8
      _ = square(&x)
      return x
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 64);
}

TEST(CodegenTest, SkipsUnreachableInstructions) {
  auto program = R"(
    func main() -> Int32
      if not (1 == 2)  
        return 10
      else             
        return 20
      end
    
      x = 12
      return x
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 10);
}

TEST(CodegenTest, ReturnInVoidFunc) {
  auto program = R"(
    func test() 
      return
    end

    func main() -> Int32
      return 10
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 10);
}

TEST(CodegenTest, BareFunctionCallWorks) {
  auto program = R"(
    func square(i: *Int32) 
      set i.* = i.* * i.*
    end

    func main() -> Int32
      value = 16
      square(&value)

      return value
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 256);
}

TEST(CodegenTest, ArrayLoopSumWorks) {
  auto program = R"(
    func main() -> Int32
      array: [4]Int32 = [1, 2, 3, 4]
    
      index: UInt64 = 0
      sum = 0
    
      loop 
        if index >= array.length break end
    
        set sum = sum + array[index]
        set index = index + 1
      end
    
      return sum
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 10);
}

struct AssignByType {
  std::string name;
  const std::string input;
  const std::string output;

  friend void PrintTo(const AssignByType& assign, std::ostream* os) {
    *os << std::format(R"(("{}", "{}"))", assign.input, assign.output);
  }
};

class AssignByTypeParamTest : public testing::TestWithParam<AssignByType> {};

// printf just prints 0 for this... I need to fpext it to a double first
// AssignByType{"Float32Assign", "Float32 = 2.22", "2.22\n"},
INSTANTIATE_TEST_SUITE_P(
    AssignBy, AssignByTypeParamTest,
    testing::Values(AssignByType{"Int8Assign", "Int8 = 9", "9\n"},
                    AssignByType{"Int16Assign", "Int16 = 9", "9\n"},
                    AssignByType{"Int32Assign", "Int32 = 9", "9\n"},
                    AssignByType{"Int64Assign", "Int64 = 9", "9\n"},
                    AssignByType{"UInt8Assign", "UInt8 = 9", "9\n"},
                    AssignByType{"UInt16Assign", "UInt16 = 9", "9\n"},
                    AssignByType{"UInt32Assign", "UInt32 = 9", "9\n"},
                    AssignByType{"UInt64Assign", "UInt64 = 9", "9\n"},
                    AssignByType{"Float64Assign", "Float64 = 2.222222",
                                 "2.222222\n"},
                    AssignByType{"BoolAssign", "Bool = 1 == 1", "1\n"}),
    ([](const testing::TestParamInfo<AssignByType>& info) -> std::string {
      return info.param.name;
    }));

TEST_P(AssignByTypeParamTest, ProducesExpectedValueAssign) {
  constexpr auto format_str = R"(
    func main() -> Int32
      x: {}
      show x
      return 0
    end
  )";

  auto program = std::format(format_str, GetParam().input);
  RUN_OUTPUT(output, str_output, program);

  ASSERT_EQ(GetParam().output, str_output);
  ASSERT_EQ(output, 0);
}

class AssignSquareTypeParamTest : public AssignByTypeParamTest {};

INSTANTIATE_TEST_SUITE_P(
    AssignSquared, AssignSquareTypeParamTest,
    testing::Values(
        AssignByType{"Int8Assign", "Int8 = 8", "64\n"},
        AssignByType{"Int16Assign", "Int16 = 16", "256\n"},
        AssignByType{"Int32Assign", "Int32 = 2048", "4194304\n"},
        AssignByType{"Int64Assign", "Int64 = 4194304", "17592186044416\n"},
        AssignByType{"UInt8Assign", "UInt8 = 8", "64\n"},
        AssignByType{"UInt16Assign", "UInt16 = 16", "256\n"},
        AssignByType{"UInt32Assign", "UInt32 = 2048", "4194304\n"},
        AssignByType{"UInt64Assign", "UInt64 = 4194304", "17592186044416\n"},
        AssignByType{"Float64Assign", "Float64 = 8.8", "77.440000\n"}

        ),
    ([](const testing::TestParamInfo<AssignByType>& info) -> std::string {
      return info.param.name;
    }));

TEST_P(AssignSquareTypeParamTest, ProducesExpectedValueSquare) {
  constexpr auto format_str = R"(
    func main() -> Int32
      x: {}
      set x = x * x
      show x
      return 0
    end
  )";

  auto program = std::format(format_str, GetParam().input);
  RUN_OUTPUT(output, str_output, program);

  ASSERT_EQ(GetParam().output, str_output);
  ASSERT_EQ(output, 0);
}

TEST(CodegenTest, ProducesArrayAccess) {
  constexpr auto program = R"(
    func main() -> Int32
      array = [1,2,3,4]
    
      elem = array[1]
    
      return elem
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 2);
}

TEST(CodegenTest, ProducesArrayAccessAndSet) {
  constexpr auto program = R"(
    func main() -> Int32
      array = [1,2,3,4]
    
      set array[3] = 99
    
      return array[3]
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 99);
}

TEST(CodegenTest, ProducesFloatArray) {
  constexpr auto program = R"(
    func main() -> Int32
      array = [1.123456, 2.234567, 3.345678]
    
      set array[1] = 2.234568
    
      show array[1]
      return 0
    end
  )";

  RUN_OUTPUT(output, str_out, program);
  ASSERT_EQ(str_out, "2.234568\n");
}

TEST(CodegenTest, ProducesMatrix) {
  constexpr auto program = R"(
    func main() -> Int32
      array = [
        [1, 2, 3], 
        [4, 5, 6], 
        [7, 8, 9],
      ]
    
      return array[0][0] + array[1][1] + array[2][2]
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 15);
}

TEST(CodegenTest, ProducesLengthOnSlices) {
  constexpr auto program = R"(
    func length(slice: []Int32) -> UInt64
      return slice.length 
    end
    
    func main() -> Int32
      array = [1, 2, 3, 4, 5, 6, 7, 8]
      slice = &array
      another_slice = slice
    
      show slice.length + length(&array) + length(another_slice)
      return 0
    end
  )";

  RUN_OUTPUT(output, str_output, program);
  ASSERT_EQ(str_output, "24\n");
  ASSERT_EQ(output, 0);
}

TEST(CodegenTest, ProducesArrayAccessOnSlices) {
  constexpr auto program = R"(
    func at(slice: []Int32, index: UInt64) -> Int32
      return slice[index]
    end
    
    func main() -> Int32
      array = [1, 2, 3, 4, 5, 6, 7, 8]
      slice = &array
      another_slice = slice
    
      return at(&array, 0) + at(slice, 1) + at(another_slice, 2)
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 6);
}

TEST(CodegenTest, CrashesOnOOBAccess) {
  constexpr auto program = R"(
    func main() -> Int32
      array = [1, 2, 3, 4, 5, 6, 7, 8]
      slice = &array
    
      return slice[10]
    end
  )";

  ASSERT_DEATH(
      RUN(output, program),
      ".*Attemped to access array outside bounds. Index: 10, array length: 8");
}

TEST(CodegenTest, ProducesSliceExpression) {
  constexpr auto program = R"(
    func sum(slice: []Int32) -> Int32
      index: UInt64 = 0
      sum = 0
      loop 
        if index >= slice.length break end

        set sum = sum + slice[index] 
        set index = index + 1
      end

      return sum
    end
    
    func main() -> Int32
      array = [1, 2, 3, 4, 5, 6, 7, 8]
    
      return sum(array[1:5])
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 14);
}

TEST(CodegenTest, ProducesSliceExpressionNoStart) {
  constexpr auto program = R"(
    func sum(slice: []Int32) -> Int32
      index: UInt64 = 0
      sum = 0
      loop 
        if index >= slice.length break end

        set sum = sum + slice[index] 
        set index = index + 1
      end

      return sum
    end
    
    func main() -> Int32
      array = [1, 2, 3, 4, 5, 6, 7, 8]
    
      return sum(array[:5])
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 15);
}

TEST(CodegenTest, ProducesSliceExpressionNoEnd) {
  constexpr auto program = R"(
    func sum(slice: []Int32) -> Int32
      index: UInt64 = 0
      sum = 0
      loop 
        if index >= slice.length break end

        set sum = sum + slice[index] 
        set index = index + 1
      end

      return sum
    end
    
    func main() -> Int32
      array = [1, 2, 3, 4, 5, 6, 7, 8]
    
      return sum(array[5:])
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 21);
}

TEST(CodegenTest, ProducesSliceExpressionNoStartNoEnd) {
  constexpr auto program = R"(
    func sum(slice: []Int32) -> Int32
      index: UInt64 = 0
      sum = 0
      loop 
        if index >= slice.length break end

        set sum = sum + slice[index] 
        set index = index + 1
      end

      return sum
    end
    
    func main() -> Int32
      array = [1, 2, 3, 4, 5, 6, 7, 8]
    
      return sum(array[:])
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 36);
}

TEST(CodegenTest, ProducesSliceTheSameAsAddressOf) {
  constexpr auto program = R"(
    func sum(slice: []Int32) -> Int32
      index: UInt64 = 0
      sum = 0
      loop 
        if index >= slice.length break end

        set sum = sum + slice[index] 
        set index = index + 1
      end

      return sum
    end
    
    func main() -> Int32
      array = [1, 2, 3, 4, 5, 6, 7, 8]
    
      return sum(&array)
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 36);
}

TEST(CodegenTest, ProducesComplexSliceExpr) {
  constexpr auto program = R"(
    func sum(slice: []Int32) -> Int32
      index: UInt64 = 0
      sum = 0
      loop 
        if index >= slice.length break end

        set sum = sum + slice[index] 
        set index = index + 1
      end
                                           
      return sum
    end
    
    func main() -> Int32
      array = [1, 2, 3, 4, 5, 6, 7, 8]
    
      slice = array[3:5]
      slice2 = slice[0:2]
    
      result = sum(slice2)
    
      return result
    end
  )";

  RUN(output, program);
  ASSERT_EQ(output, 9);
}

TEST(CodegenTest, ProducesStringSlice) {
  constexpr auto program = R"(
    func main() -> Int32
      slice = "Hello there!"
    
      show slice[:5]
      return 0
    end
  )";

  RUN_OUTPUT(output, output_str, program);
  ASSERT_EQ(output_str, "Hello\n");
}

TEST(CodegenTest, ProducesStringArray) {
  constexpr auto program = R"(
    func main() -> Int32
      array: [12]UInt8 = "Hello there!"
    
      show array[6:]
      return 0
    end
  )";

  RUN_OUTPUT(output, output_str, program);
  ASSERT_EQ(output_str, "there!\n");
}

TEST(CodegenTest, CrashesOnSliceStartOutsideBounds) {
  constexpr auto program = R"(
    func main() -> Int32
      array = [1, 2, 3, 4, 5, 6, 7, 8]
      slice = &array
      slice2 = slice[9:]
    
      return slice[3]
    end
  )";

  ASSERT_DEATH(
      RUN(output, program),
      ".*Attemped to access array outside bounds. Index: 9, array length: 8");
}

TEST(CodegenTest, CrashesOnSliceEndOutsideBounds) {
  constexpr auto program = R"(
    func main() -> Int32
      array = [1, 2, 3, 4, 5, 6, 7, 8]
      slice = &array
      slice2 = slice[3:9]
    
      return slice[3]
    end
  )";

  ASSERT_DEATH(
      RUN(output, program),
      ".*Attemped to access array outside bounds. Index: 9, array length: 8");
}

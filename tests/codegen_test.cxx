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
  type_checker.visit_statement_node(root.get());

  auto codegen = std::make_unique<CodegenVisitor>(&context);
  root->accept(*codegen);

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

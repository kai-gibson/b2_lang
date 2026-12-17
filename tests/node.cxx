#include "node.h"

#include "ast_rewrite.h"
#include "context.h"
#include "lexer.h"
#include "parser.h"
#include "type_check_visitor.h"

auto parse_functions(const std::string& program, Nodes& nodes) -> void {
  auto tokens = Lexer("test.b", program).tokenise();
  auto parser = Parser(tokens);

  auto root = parser.parse_top_level();

  auto result = cast_stmt<ProgramStmt>(root.get());
  ASSERT_NE(result, nullptr);
  nodes = std::move(result->functions);
}

auto parse_statements(const std::string& body, Nodes& nodes) -> void {
  std::string program = "func main() -> Int32 " + body + " return 0 end";

  auto tokens = Lexer("test.b", program).tokenise();
  auto parser = Parser(tokens);

  auto node = parser.parse_top_level();

  auto prog = cast_stmt<ProgramStmt>(node.get());
  ASSERT_NE(prog, nullptr) << "ProgramStmt not generated in parse_statements";

  ASSERT_EQ(prog->functions.size(), 1) << "Function not generated correctly";
  auto fn = cast_stmt<FunctionDeclarationStmt>(prog->functions.at(0).get());
  ASSERT_NE(fn, nullptr) << "Function not generated in parse_statements";

  auto block = cast_stmt<BlockStmt>(fn->statements.get());
  ASSERT_FALSE(block->statements.empty()) << "No statements generated";
  auto ret = cast_stmt<ReturnStmt>(block->statements.back().get());
  ASSERT_NE(ret, nullptr)
      << "Return statemnt not generated in parse_statements";

  block->statements.pop_back();  // remove return statement

  nodes = std::move(block->statements);
}

auto parse_statement(const std::string& body, StmtNode& node) -> void {
  Nodes nodes;
  ASSERT_NO_FATAL_FAILURE(parse_statements(body, nodes));

  ASSERT_GT(nodes.size(), 0) << "Failed to generate statements";
  ASSERT_EQ(nodes.size(), 1) << "Prefer parse_statements for > 1 statements";
  node = std::move(nodes.at(0));
}

auto check_functions(const std::string& program, Nodes& nodes) -> void {
  auto tokens = Lexer("test.b", program).tokenise();
  auto parser = Parser(tokens);

  auto root = parser.parse_top_level();

  auto context = Context("test.b", program);
  auto type_checker = TypeCheckVisitor(&context);
  type_checker.visit_statement(root.get());

  auto result = cast_stmt<ProgramStmt>(root.get());
  ASSERT_NE(result, nullptr);
  nodes = std::move(result->functions);
}

auto check_statements(const std::string& body, Nodes& nodes) -> void {
  std::string program = "func main() -> Int32 " + body + " return 0 end";

  auto tokens = Lexer("test.b", program).tokenise();
  auto parser = Parser(tokens);

  auto node = parser.parse_top_level();

  auto context = Context("test.b", program);
  auto type_checker = TypeCheckVisitor(&context);
  type_checker.visit_statement(node.get());

  auto prog = cast_stmt<ProgramStmt>(node.get());
  ASSERT_NE(prog, nullptr) << "ProgramStmt not generated in parse_statements";

  ASSERT_EQ(prog->functions.size(), 1) << "Function not generated correctly";
  auto fn = cast_stmt<FunctionDeclarationStmt>(prog->functions.at(0).get());
  ASSERT_NE(fn, nullptr) << "Function not generated in parse_statements";

  auto block = cast_stmt<BlockStmt>(fn->statements.get());
  ASSERT_FALSE(block->statements.empty()) << "No statements generated";
  auto ret = cast_stmt<ReturnStmt>(block->statements.back().get());
  ASSERT_NE(ret, nullptr)
      << "Return statemnt not generated in parse_statements";

  block->statements.pop_back();  // remove return statement

  nodes = std::move(block->statements);
}

auto check_statement(const std::string& body, StmtNode& node) -> void {
  Nodes nodes;
  ASSERT_NO_FATAL_FAILURE(check_statements(body, nodes));

  ASSERT_GT(nodes.size(), 0) << "Failed to generate statements";
  ASSERT_EQ(nodes.size(), 1) << "Prefer parse_statements for > 1 statements";
  node = std::move(nodes.at(0));
}

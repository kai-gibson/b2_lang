#include "frontend.h"

#include <iostream>

#include "codegen/code_generation_visitor.h"
#include "context.h"
#include "file_io.h"
#include "lexer.h"
#include "parser.h"
#include "print_visitor.h"
#include "type_check_visitor.h"

void compile(const std::string& filename, bool output_llvm, bool output_tokens,
             bool output_ast) {
  auto file_data = read_entire_file(filename);
  if (!file_data.has_value()) {
    std::cerr << "Error reading file: " << file_data.error().what() << '\n';
    return;
  }

  auto context = Context(filename, *file_data);

  Lexer lexer(filename, *file_data);
  context.tokens = lexer.tokenise();

  if (output_tokens) std::cout << context.tokens;

  auto parser = Parser(context.tokens);
  context.root = parser.parse_top_level();

  TypeCheckVisitor type_checker(&context);

  type_checker.visit_statement(context.root.get());

  if (output_ast) {
    PrintVisitor v;
    v.visit(context.root.get());
    std::cout << v.printer.to_string() << '\n';
  }

  CodegenVisitor codegen(&context);
  codegen.visit(context.root.get());

  if (output_llvm) codegen.output_llvm(filename);

  codegen.compile();
}

#include "frontend.h"

#include <iostream>

#include "codegen/code_generation_visitor.h"
#include "context.h"
#include "file_io.h"
#include "lexer.h"
#include "parser.h"
#include "print_visitor.h"
#include "type_check_visitor.h"
#include "utils/time.h"

void compile(const std::string& filename, bool output_llvm, bool output_tokens,
             bool output_ast) {
  auto file_data = read_entire_file(filename);
  if (!file_data.has_value()) {
    std::cerr << "Error reading file: " << file_data.error().what() << '\n';
    return;
  }

  auto context = Context(filename, *file_data);

  auto time_span = TimeSpan();

  time_span.start();
  Lexer lexer(filename, *file_data);
  context.tokens = lexer.tokenise();
  time_span.end();

  double lexer_time = time_span.duration();

  if (output_tokens) std::cout << context.tokens;

  time_span.start();
  auto parser = Parser(context.tokens);
  context.root = parser.parse_top_level();
  time_span.end();

  double parser_time = time_span.duration();

  time_span.start();
  TypeCheckVisitor type_checker(&context);

  type_checker.visit_statement(context.root.get());
  time_span.end();

  double type_check_time = time_span.duration();

  if (output_ast) {
    PrintVisitor v;
    v.visit(context.root.get());
    std::cout << v.printer.to_string() << '\n';
  }

  time_span.start();
  CodegenVisitor codegen(&context);
  codegen.visit(context.root.get());

  if (output_llvm) codegen.output_llvm(filename);

  codegen.compile();
  time_span.end();

  auto codegen_time = time_span.duration();

  std::cout << "Build time:\n"
            << "  Lexer:        " << lexer_time << "ms\n"
            << "  Parser:       " << parser_time << "ms\n"
            << "  Type Checker: " << type_check_time << "ms\n"
            << "  Codegen:      " << codegen_time << "ms\n"
            << "  Total:        "
            << lexer_time + parser_time + type_check_time + codegen_time
            << "ms\n";
}

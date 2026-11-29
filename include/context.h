#ifndef CONTEXT_H
#define CONTEXT_H

#include <string>

#include "ast.h"
#include "lexer.h"
#include "type_example.h"

struct Context {
  const std::string& file_name;
  const std::string& file_data;

  std::vector<Token> tokens;
  std::unique_ptr<ASTNode> root;

  std::pmr::monotonic_buffer_resource arena;
  TypeInterner type_interner;

  Context(const std::string& file_name, const std::string& file_data)
      : file_name(file_name), file_data(file_data), type_interner(&arena) {}
};

#endif  // CONTEXT_H

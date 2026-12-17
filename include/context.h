#ifndef CONTEXT_H
#define CONTEXT_H

#include <span>
#include <string>

#include "ast_rewrite.h"
#include "lexer.h"
#include "types.h"

struct Context {
  const std::string& file_name;
  const std::string& file_data;

  std::vector<Token> tokens;
  std::unique_ptr<Statement> root;

  std::pmr::monotonic_buffer_resource arena;
  TypeInterner type_interner;

  template <class T>
  auto allocate_span(size_t size) -> std::span<T> {
    std::pmr::polymorphic_allocator<T> alloc{&arena};

    T* ptr = alloc.allocate(size);

    std::uninitialized_value_construct_n(ptr, size);

    return std::span<T>(ptr, size);
  }

  Context(const std::string& file_name, const std::string& file_data)
      : file_name(file_name), file_data(file_data), type_interner(&arena) {}
};

#endif  // CONTEXT_H

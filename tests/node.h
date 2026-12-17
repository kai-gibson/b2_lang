#ifndef NODE_H
#define NODE_H

#include <gtest/gtest.h>

#include "ast_rewrite.h"

using Nodes = std::vector<std::unique_ptr<Statement>>;
using StmtNode = std::unique_ptr<Statement>;
using ExprNode = std::unique_ptr<Expression>;

auto parse_functions(const std::string& program, Nodes& nodes) -> void;

auto parse_statements(const std::string& body, Nodes& nodes) -> void;

auto parse_statement(const std::string& body, StmtNode& node) -> void;

// I would never use this in prod code, but it's great here.
// parser helpers
#define PARSE_STMT(NAME, PROGRAM) \
  StmtNode NAME;                  \
  ASSERT_NO_FATAL_FAILURE(parse_statement(PROGRAM, NAME));

#define PARSE_STMTS(NAME, BODY) \
  Nodes NAME;                   \
  ASSERT_NO_FATAL_FAILURE(parse_statements(BODY, NAME));

#define PARSE_FNS(NAME, BODY) \
  Nodes NAME;                 \
  ASSERT_NO_FATAL_FAILURE(parse_functions(BODY, NAME));

auto check_functions(const std::string& program, Nodes& nodes) -> void;
auto check_statements(const std::string& body, Nodes& nodes) -> void;
auto check_statement(const std::string& body, StmtNode& node) -> void;

// typecheck helpers
#define CHECK_STMT(NAME, STMT) \
  StmtNode NAME;               \
  ASSERT_NO_FATAL_FAILURE(check_statement(STMT, NAME));

#define CHECK_STMTS(NAME, BODY) \
  Nodes NAME;                   \
  ASSERT_NO_FATAL_FAILURE(check_statements(BODY, NAME));

#define CHECK_FNS(NAME, BODY) \
  Nodes NAME;                 \
  ASSERT_NO_FATAL_FAILURE(check_functions(BODY, NAME));

#define CHECK_STMT_THROWS(NAME, PROGRAM, EXCEPTION_TYPE, EXCEPTION_STR) \
  StmtNode NAME;                                                        \
  using ::testing::HasSubstr;                                           \
  using ::testing::Not;                                                 \
  try {                                                                 \
    ASSERT_NO_FATAL_FAILURE(check_statement(PROGRAM, NAME));            \
  } catch (EXCEPTION_TYPE e) {                                          \
    ASSERT_THAT(e.what(), HasSubstr(EXCEPTION_STR));                    \
  }

#define CHECK_STMTS_THROWS(NAME, PROGRAM, EXCEPTION_TYPE, EXCEPTION_STR) \
  Nodes NAME;                                                            \
  using ::testing::HasSubstr;                                            \
  using ::testing::Not;                                                  \
  try {                                                                  \
    ASSERT_NO_FATAL_FAILURE(check_statements(PROGRAM, NAME));            \
  } catch (EXCEPTION_TYPE e) {                                           \
    ASSERT_THAT(e.what(), HasSubstr(EXCEPTION_STR));                     \
  }

#endif  // NODE_H

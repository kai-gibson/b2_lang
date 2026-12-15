#ifndef VISITOR_H
#define VISITOR_H

#include "ast.h"

struct Visitor {
  virtual void visit(FloatLiteralExpression& expr) = 0;
  virtual void visit(BinaryExpression& expr) = 0;
  virtual void visit(VariableExpression& expr) = 0;
  virtual void visit(Program& expr) = 0;
  virtual void visit(VariableDeclarationStatement& expr) = 0;
  virtual void visit(VariableAssignmentStatement& expr) = 0;
  virtual void visit(ShowStatement& expr) = 0;
  virtual void visit(FunctionDeclaration& expr) = 0;
  virtual void visit(FunctionCall& expr) = 0;
  virtual void visit(ReturnStatement& expr) = 0;
  virtual void visit(TypeExpression& expr) = 0;
  virtual void visit(IntLiteralExpression& expr) = 0;
  virtual void visit(IfStatement& expr) = 0;
  virtual void visit(BlockStatement& expr) = 0;
  virtual void visit(LoopStatement& expr) = 0;
  virtual void visit(BreakStatement& expr) = 0;
  virtual void visit(CycleStatement& expr) = 0;
  virtual void visit(PointerTypeExpression& expr) = 0;
  virtual void visit(UnaryExpression& expr) = 0;
  virtual void visit(AddressOfExpression& expr) = 0;
  virtual void visit(DereferenceExpression& expr) = 0;
  virtual void visit(FunctionParameterStatement& stmt) = 0;
  virtual void visit(ArrayTypeExpression& expr) = 0;
  virtual void visit(ArrayLiteralExpression& expr) = 0;
  virtual void visit(ArrayAccessExpression& expr) = 0;
  virtual void visit(DotAccessExpression& expr) = 0;
  virtual void visit(SliceTypeExpression& expr) = 0;
};

#endif  // VISITOR_H

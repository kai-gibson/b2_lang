#include "ast_rewrite.h"
#include "visitor.h"

void FloatLiteralExpression::accept(Visitor& v) { v.visit(*this); }
void BinaryExpression::accept(Visitor& v) { v.visit(*this); }
void VariableExpression::accept(Visitor& v) { v.visit(*this); }
void Program::accept(Visitor& v) { v.visit(*this); }
void VariableDeclarationStatement::accept(Visitor& v) { v.visit(*this); }
void VariableAssignmentStatement::accept(Visitor& v) { v.visit(*this); }
void ShowStatement::accept(Visitor& v) { v.visit(*this); }
void FunctionDeclaration::accept(Visitor& v) { v.visit(*this); }
void FunctionCall::accept(Visitor& v) { v.visit(*this); }
void ReturnStatement::accept(Visitor& v) { v.visit(*this); }
void TypeExpression::accept(Visitor& v) { v.visit(*this); }
void IntLiteralExpression::accept(Visitor& v) { v.visit(*this); }
void IfStatement::accept(Visitor& v) { v.visit(*this); }
void BlockStatement::accept(Visitor& v) { v.visit(*this); }
void LoopStatement::accept(Visitor& v) { v.visit(*this); }
void BreakStatement::accept(Visitor& v) { v.visit(*this); }
void CycleStatement::accept(Visitor& v) { v.visit(*this); }
void PointerTypeExpression::accept(Visitor& v) { v.visit(*this); }
void UnaryExpression::accept(Visitor& v) { v.visit(*this); }
void AddressOfExpression::accept(Visitor& v) { v.visit(*this); }
void DereferenceExpression::accept(Visitor& v) { v.visit(*this); }
void FunctionParameterStatement::accept(Visitor& v) { v.visit(*this); }
void ArrayTypeExpression::accept(Visitor& v) { v.visit(*this); }
void ArrayLiteralExpression::accept(Visitor& v) { v.visit(*this); }
void ArrayAccessExpression::accept(Visitor& v) { v.visit(*this); }
void DotAccessExpression::accept(Visitor& v) { v.visit(*this); }
void SliceTypeExpression::accept(Visitor& v) { v.visit(*this); }

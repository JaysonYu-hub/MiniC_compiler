#include "ast/ast.hpp"
namespace minic {
const char* typeName(Type t) {
    return t == Type::Int ? "int" : t == Type::Bool ? "bool" : "unknown";
}
const char* opName(Op op) {
    static const char* names[] = {"+", "-", "*", "/", "<", ">", "<=", ">=", "==", "!=", "&&", "||", "!"};
    return names[static_cast<int>(op)];
}
ExprPtr literal(Position p, int64_t v, Type t) {
    auto e = std::make_unique<Expr>(Expr::Kind::Literal, p); e->value = v; e->type = t; return e;
}
ExprPtr unary(Position p, Op op, ExprPtr operand) {
    auto e = std::make_unique<Expr>(Expr::Kind::Unary, p);
    e->op = op; e->left = std::move(operand); return e;
}
ExprPtr binary(Position p, Op op, ExprPtr left, ExprPtr right) {
    auto e = std::make_unique<Expr>(Expr::Kind::Binary, p);
    e->op = op; e->left = std::move(left); e->right = std::move(right); return e;
}
static void printExpr(const Expr& e, std::ostream& out, int depth) {
    out << std::string(depth * 2, ' ');
    switch (e.kind) {
    case Expr::Kind::Literal: out << "Literal " << e.value << " : " << typeName(e.type); break;
    case Expr::Kind::Name: out << "Name " << e.name; break;
    case Expr::Kind::Unary: out << "Unary " << opName(e.op); break;
    case Expr::Kind::Binary: out << "Binary " << opName(e.op); break;
    }
    out << " @" << e.pos.line << ':' << e.pos.column << '\n';
    if (e.left) printExpr(*e.left, out, depth + 1);
    if (e.right) printExpr(*e.right, out, depth + 1);
}
static void printStmt(const Stmt& s, std::ostream& out, int depth) {
    static const char* names[] = {"Block", "Decl", "Assign", "If", "While", "Empty", "Return"};
    out << std::string(depth * 2, ' ') << names[static_cast<int>(s.kind)];
    if (s.kind == Stmt::Kind::Decl) out << ' ' << typeName(s.declaredType);
    if (s.kind == Stmt::Kind::Assign) out << ' ' << s.name;
    out << " @" << s.pos.line << ':' << s.pos.column << '\n';
    for (const auto& b : s.bindings) {
        out << std::string((depth + 1) * 2, ' ') << "Binding " << b.name << '\n';
        if (b.initializer) printExpr(*b.initializer, out, depth + 2);
    }
    if (s.expression) printExpr(*s.expression, out, depth + 1);
    for (const auto& item : s.items) printStmt(*item, out, depth + 1);
    if (s.body) { out << std::string((depth + 1) * 2, ' ') << "Body\n"; printStmt(*s.body, out, depth + 2); }
    if (s.alternative) { out << std::string((depth + 1) * 2, ' ') << "Else\n"; printStmt(*s.alternative, out, depth + 2); }
}
void printAST(const Program& p, std::ostream& out) {
    out << (p.hasMain ? "Program main\n" : "Program\n"); printStmt(*p.root, out, 1);
}
}

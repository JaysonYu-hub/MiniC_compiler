#include "ast/ast.hpp"

namespace minic {

const char* typeName(Type type) {
    switch (type) {
    case Type::Int:
        return "int";
    case Type::Bool:
        return "bool";
    case Type::Unknown:
        return "unknown";
    }
    throw std::logic_error("unknown AST type");
}

const char* opName(Op op) {
    static const char* names[] = {
        "+", "-", "*", "/", "<", ">", "<=", ">=", "==", "!=", "&&", "||", "!"
    };
    return names[static_cast<int>(op)];
}

static void indent(std::ostream& out, int depth) {
    out << std::string(depth * 2, ' ');
}

static void location(std::ostream& out, Position pos) {
    out << " @" << pos.line << ':' << pos.column << '\n';
}

void PrimaryExprAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "Literal " << value << " : " << typeName(type);
    location(out, pos);
}

void LValAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "Name " << name;
    location(out, pos);
}

void UnaryExprAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "Unary " << opName(op);
    location(out, pos);
    operand->Dump(out, depth + 1);
}

void BinaryExprAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "Binary " << opName(op);
    location(out, pos);
    left->Dump(out, depth + 1);
    right->Dump(out, depth + 1);
}

void VarDefAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "Binding " << name << '\n';
    if (init_val != nullptr) {
        init_val->Dump(out, depth + 1);
    }
}

void VarDeclAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "Decl " << typeName(declaredType);
    location(out, pos);
    for (const auto& definition : var_defs) {
        definition->Dump(out, depth + 1);
    }
}

void BlockAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "Block";
    location(out, pos);
    for (const auto& item : items) {
        item->Dump(out, depth + 1);
    }
}

void AssignAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "Assign " << lval->name;
    location(out, pos);
    exp->Dump(out, depth + 1);
}

void IfElseAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "If";
    location(out, pos);
    condition->Dump(out, depth + 1);

    indent(out, depth + 1);
    out << "Body\n";
    then_stmt->Dump(out, depth + 2);

    if (else_stmt != nullptr) {
        indent(out, depth + 1);
        out << "Else\n";
        else_stmt->Dump(out, depth + 2);
    }
}

void WhileAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "While";
    location(out, pos);
    condition->Dump(out, depth + 1);
    indent(out, depth + 1);
    out << "Body\n";
    body->Dump(out, depth + 2);
}

void ReturnAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "Return";
    location(out, pos);
    exp->Dump(out, depth + 1);
}

void EmptyStmtAST::Dump(std::ostream& out, int depth) const {
    indent(out, depth);
    out << "Empty";
    location(out, pos);
}

void printAST(const Program& program, std::ostream& out) {
    out << (program.hasMain ? "Program main\n" : "Program\n");
    program.root->Dump(out, 1);
}

} // namespace minic

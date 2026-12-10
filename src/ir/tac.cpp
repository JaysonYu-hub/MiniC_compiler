#include "ir/tac.hpp"
namespace minic {
static Operand constant(int64_t n) { return {Operand::Kind::Constant, n}; }
static Operand variable(int id) { return {Operand::Kind::Variable, id}; }
Operand TACGenerator::temp() { return {Operand::Kind::Temporary, result_.temporaries++}; }
int TACGenerator::label() { return nextLabel_++; }
void TACGenerator::mark(int n, Position p) { Instruction i{Instruction::Kind::Label, p}; i.target = n; result_.code.push_back(i); }
void TACGenerator::jump(int n, Position p) { Instruction i{Instruction::Kind::Jump, p}; i.target = n; result_.code.push_back(i); }
void TACGenerator::move(Operand d, Operand s, Position p) {
    Instruction i{Instruction::Kind::Move, p}; i.destination = d; i.left = s; result_.code.push_back(i);
}
Operand TACGenerator::expression(const Expr& e) {
    if (e.kind == Expr::Kind::Literal) return constant(e.value);
    if (e.kind == Expr::Kind::Name) return variable(e.symbol);
    const auto left = expression(*e.left);
    const auto result = temp();
    if (e.kind == Expr::Kind::Unary) {
        Instruction i{Instruction::Kind::Unary, e.pos};
        i.destination = result; i.left = left; i.op = e.op; result_.code.push_back(i);
    } else if (e.op == Op::And || e.op == Op::Or) {
        const int rhs = label(), end = label();
        const bool isAnd = e.op == Op::And;
        move(result, constant(isAnd ? 0 : 1), e.pos);
        Instruction branch{Instruction::Kind::Branch, e.pos}; branch.left = left;
        branch.target = isAnd ? rhs : end; branch.alternative = isAnd ? end : rhs;
        result_.code.push_back(branch);
        mark(rhs, e.pos);
        // 右操作数的指令放在 rhs 块内，不能提前计算，否则短路失效。
        move(result, expression(*e.right), e.pos);
        mark(end, e.pos);
    } else {
        const auto right = expression(*e.right);
        Instruction i{Instruction::Kind::Binary, e.pos};
        i.destination = result; i.left = left; i.right = right; i.op = e.op; result_.code.push_back(i);
    }
    return result;
}
void TACGenerator::statement(const Stmt& s) {
    switch (s.kind) {
    case Stmt::Kind::Block: for (const auto& item : s.items) statement(*item); break;
    case Stmt::Kind::Decl:
        for (const auto& b : s.bindings)
            if (b.initializer) move(variable(b.symbol), expression(*b.initializer), b.pos);
        break;
    case Stmt::Kind::Assign: move(variable(s.symbol), expression(*s.expression), s.pos); break;
    case Stmt::Kind::If: {
        const auto condition = expression(*s.expression);
        const int yes = label(), no = label(), end = label();
        Instruction i{Instruction::Kind::Branch, s.pos}; i.left = condition; i.target = yes; i.alternative = no;
        result_.code.push_back(i);
        mark(yes, s.pos); statement(*s.body); jump(end, s.pos);
        mark(no, s.pos); if (s.alternative) statement(*s.alternative);
        mark(end, s.pos); break;
    }
    case Stmt::Kind::While: {
        const int head = label(), body = label(), end = label();
        mark(head, s.pos); const auto condition = expression(*s.expression);
        Instruction i{Instruction::Kind::Branch, s.pos}; i.left = condition; i.target = body; i.alternative = end;
        result_.code.push_back(i);
        mark(body, s.pos); statement(*s.body); jump(head, s.pos); mark(end, s.pos); break;
    }
    case Stmt::Kind::Return: {
        const auto value = expression(*s.expression);
        Instruction i{Instruction::Kind::Return, s.pos}; i.left = value; result_.code.push_back(i); break;
    }
    case Stmt::Kind::Empty: break;
    }
}
TACProgram TACGenerator::generate(const Program& p, const SemanticResult& symbols) {
    result_ = {}; nextLabel_ = 0; result_.symbols = symbols.symbols;
    statement(*p.root); return std::move(result_);
}
static std::string operand(Operand o) {
    if (o.kind == Operand::Kind::Constant) return std::to_string(o.value);
    return std::string(o.kind == Operand::Kind::Variable ? "v" : "t") + std::to_string(o.value);
}
void printTAC(const TACProgram& p, std::ostream& out) {
    for (const auto& i : p.code) {
        switch (i.kind) {
        case Instruction::Kind::Move: out << operand(i.destination) << " = " << operand(i.left); break;
        case Instruction::Kind::Unary: out << operand(i.destination) << " = " << opName(i.op) << ' ' << operand(i.left); break;
        case Instruction::Kind::Binary: out << operand(i.destination) << " = " << operand(i.left) << ' ' << opName(i.op) << ' ' << operand(i.right); break;
        case Instruction::Kind::Label: out << "Label L" << i.target; break;
        case Instruction::Kind::Jump: out << "Jmp L" << i.target; break;
        case Instruction::Kind::Branch: out << "Cjmp (" << operand(i.left) << ", L" << i.target << ", L" << i.alternative << ')'; break;
        case Instruction::Kind::Return: out << "Return " << operand(i.left); break;
        }
        out << '\n';
    }
}
}

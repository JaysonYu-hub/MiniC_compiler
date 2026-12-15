#pragma once
#include "semantic/semantic.hpp"
namespace minic {
struct Operand {
    enum class Kind { Constant, Variable, Temporary } kind = Kind::Constant;
    int64_t value = 0;
};
struct Instruction {
    enum class Kind { Move, Unary, Binary, Label, Jump, Branch, Return } kind;
    Position pos;
    Operand destination{}, left{}, right{};
    Op op = Op::Plus;
    int target = -1, alternative = -1;
};
struct TACProgram {
    std::vector<Instruction> code;
    int temporaries = 0;
    std::vector<Symbol> symbols;
};
class TACGenerator {
    TACProgram result_;
    int nextLabel_ = 0;
    Operand temp();
    int label();
    void mark(int label, Position pos);
    void jump(int label, Position pos);
    void move(Operand dest, Operand src, Position pos);
    Operand expression(const ExprAST& expression);
    void statement(const StmtAST& statement);
public:
    TACProgram generate(const Program& p, const SemanticResult& symbols);
};
void printTACInstruction(const Instruction& instruction, std::ostream& out);
void printTAC(const TACProgram& program, std::ostream& out);
}

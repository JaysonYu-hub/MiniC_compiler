#pragma once
#include "ir/tac.hpp"
namespace minic {
enum class VMOp { Push, Load, Store, Add, Sub, Mul, Div, Neg, Not, Lt, Gt, Le, Ge,
                  Eq, Ne, Jump, JumpTrue, Return, Halt };
struct VMInstruction { VMOp op; int64_t argument = 0; Position pos; };
struct VMProgram {
    std::vector<VMInstruction> code;
    int slots = 0;
    std::vector<Symbol> symbols;
};
VMProgram lower(const TACProgram& program);
void printTarget(const VMProgram& program, std::ostream& out);
VMProgram readTarget(std::istream& input);
}

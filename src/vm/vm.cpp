#include "vm/vm.hpp"
#include <limits>
namespace minic {
ExecutionResult execute(const VMProgram& p, size_t limit) {
    ExecutionResult r; r.slots.resize(p.slots);
    std::vector<int64_t> stack;
    size_t pc = 0;
    while (pc < p.code.size()) {
        const auto& i = p.code[pc];
        if (r.steps++ >= limit) throw Diagnostic("runtime", i.pos, "instruction limit exceeded");
        ++pc;
        auto pop = [&]() {
            if (stack.empty()) throw Diagnostic("runtime", i.pos, "operand stack underflow");
            auto value = stack.back(); stack.pop_back(); return value;
        };
        auto checked = [&](int64_t value) {
            if (value < INT32_MIN || value > INT32_MAX)
                throw Diagnostic("runtime", i.pos, "32-bit integer overflow");
            stack.push_back(value);
        };
        auto jump = [&]() {
            if (i.argument < 0 || static_cast<size_t>(i.argument) >= p.code.size())
                throw Diagnostic("runtime", i.pos, "invalid jump target");
            pc = static_cast<size_t>(i.argument);
        };
        auto slot = [&]() -> std::optional<int64_t>& {
            if (i.argument < 0 || static_cast<size_t>(i.argument) >= r.slots.size())
                throw Diagnostic("runtime", i.pos, "invalid storage slot");
            return r.slots[static_cast<size_t>(i.argument)];
        };
        switch (i.op) {
        case VMOp::Push: checked(i.argument); break;
        case VMOp::Load: {
            auto& value = slot();
            if (!value) throw Diagnostic("runtime", i.pos, "load of uninitialized slot");
            stack.push_back(*value); break;
        }
        case VMOp::Store: slot() = pop(); break;
        case VMOp::Jump: jump(); break;
        case VMOp::JumpTrue: if (pop() != 0) jump(); break;
        case VMOp::Neg: checked(-pop()); break;
        case VMOp::Not: stack.push_back(pop() == 0); break;
        case VMOp::Return: r.returnValue = pop(); [[fallthrough]];
        case VMOp::Halt:
            if (!stack.empty()) throw Diagnostic("runtime", i.pos, "nonempty operand stack at termination");
            return r;
        default: {
            // 二元指令先弹出右操作数，减法和除法不能颠倒次序。
            const auto right = pop(), left = pop();
            switch (i.op) {
            case VMOp::Add: checked(left + right); break;
            case VMOp::Sub: checked(left - right); break;
            case VMOp::Mul: checked(left * right); break;
            case VMOp::Div:
                if (right == 0) throw Diagnostic("runtime", i.pos, "division by zero");
                checked(left / right); break;
            case VMOp::Lt: stack.push_back(left < right); break;
            case VMOp::Gt: stack.push_back(left > right); break;
            case VMOp::Le: stack.push_back(left <= right); break;
            case VMOp::Ge: stack.push_back(left >= right); break;
            case VMOp::Eq: stack.push_back(left == right); break;
            case VMOp::Ne: stack.push_back(left != right); break;
            default: throw std::logic_error("invalid VM opcode");
            }
        }
        }
    }
    throw Diagnostic("runtime", {}, "program ended without HALT");
}
void printResult(const VMProgram& p, const ExecutionResult& r, std::ostream& out) {
    for (const auto& s : p.symbols) {
        out << 'v' << s.id << ' ' << s.name << " [scope " << s.scope << "] = ";
        const auto& value = r.slots.at(s.id);
        if (!value) out << "<uninitialized>";
        else if (s.type == Type::Bool) out << (*value ? "true" : "false");
        else out << *value;
        out << '\n';
    }
    out << "return = " << r.returnValue << "\nsteps = " << r.steps << '\n';
}
}

#include "backend/backend.hpp"
#include <map>
#include <sstream>
namespace minic {
VMProgram lower(const TACProgram& p) {
    VMProgram out;
    out.symbols = p.symbols;
    out.slots = static_cast<int>(p.symbols.size()) + p.temporaries;
    std::map<int, size_t> labels;
    std::vector<std::pair<size_t, int>> fixups;
    auto emit = [&](VMOp op, int64_t arg, Position pos) { out.code.push_back({op, arg, pos}); };
    auto slot = [&](Operand o) -> int64_t {
        if (o.kind == Operand::Kind::Variable) return o.value;
        if (o.kind == Operand::Kind::Temporary) return p.symbols.size() + o.value;
        throw std::logic_error("constant cannot be a destination");
    };
    auto load = [&](Operand o, Position pos) {
        if (o.kind == Operand::Kind::Constant) emit(VMOp::Push, o.value, pos);
        else emit(VMOp::Load, slot(o), pos);
    };
    auto jump = [&](VMOp op, int label, Position pos) {
        fixups.emplace_back(out.code.size(), label); emit(op, -1, pos);
    };
    for (const auto& i : p.code) {
        switch (i.kind) {
        case Instruction::Kind::Label:
            if (!labels.emplace(i.target, out.code.size()).second) throw std::logic_error("duplicate TAC label");
            break;
        case Instruction::Kind::Jump: jump(VMOp::Jump, i.target, i.pos); break;
        case Instruction::Kind::Branch:
            load(i.left, i.pos); jump(VMOp::JumpTrue, i.target, i.pos); jump(VMOp::Jump, i.alternative, i.pos); break;
        case Instruction::Kind::Return: load(i.left, i.pos); emit(VMOp::Return, 0, i.pos); break;
        case Instruction::Kind::Move:
            load(i.left, i.pos); emit(VMOp::Store, slot(i.destination), i.pos); break;
        case Instruction::Kind::Unary:
            load(i.left, i.pos);
            if (i.op == Op::Minus) emit(VMOp::Neg, 0, i.pos);
            else if (i.op == Op::Not) emit(VMOp::Not, 0, i.pos);
            else if (i.op != Op::Plus) throw std::logic_error("invalid unary TAC");
            emit(VMOp::Store, slot(i.destination), i.pos); break;
        case Instruction::Kind::Binary: {
            load(i.left, i.pos); load(i.right, i.pos);
            VMOp op;
            switch (i.op) {
            case Op::Plus: op = VMOp::Add; break; case Op::Minus: op = VMOp::Sub; break;
            case Op::Multiply: op = VMOp::Mul; break; case Op::Divide: op = VMOp::Div; break;
            case Op::Less: op = VMOp::Lt; break; case Op::Greater: op = VMOp::Gt; break;
            case Op::LessEqual: op = VMOp::Le; break; case Op::GreaterEqual: op = VMOp::Ge; break;
            case Op::Equal: op = VMOp::Eq; break; case Op::NotEqual: op = VMOp::Ne; break;
            default: throw std::logic_error("logical operators must be lowered to branches");
            }
            emit(op, 0, i.pos); emit(VMOp::Store, slot(i.destination), i.pos); break;
        }
        }
    }
    emit(VMOp::Halt, 0, {});
    // Label 不占目标指令空间；全部指令生成后才回填实际 PC。
    for (const auto& [pc, label] : fixups) {
        auto it = labels.find(label);
        if (it == labels.end()) throw std::logic_error("undefined TAC label");
        out.code[pc].argument = static_cast<int64_t>(it->second);
    }
    return out;
}
void printTarget(const VMProgram& p, std::ostream& out) {
    static const char* names[] = {"PUSH", "LOAD", "STORE", "ADD", "SUB", "MUL", "DIV", "NEG", "NOT",
        "LT", "GT", "LE", "GE", "EQ", "NE", "JMP", "JTRUE", "RET", "HALT"};
    out << "slots " << p.slots << '\n';
    for (const auto& s : p.symbols)
        out << "symbol " << s.id << ' ' << s.name << ' ' << typeName(s.type) << ' '
            << s.scope << ' ' << s.pos.line << ' ' << s.pos.column << '\n';
    for (size_t pc = 0; pc < p.code.size(); ++pc) {
        const auto& i = p.code[pc]; out << pc << ": " << names[static_cast<int>(i.op)];
        if (i.op == VMOp::Push || i.op == VMOp::Load || i.op == VMOp::Store ||
            i.op == VMOp::Jump || i.op == VMOp::JumpTrue) out << ' ' << i.argument;
        out << " # " << i.pos.line << ' ' << i.pos.column << '\n';
    }
}
VMProgram readTarget(std::istream& input) {
    VMProgram p;
    std::string line, word;
    int lineNumber = 1;
    auto fail = [&]() { throw Diagnostic("target", {lineNumber, 1}, "invalid VM file"); };
    if (!std::getline(input, line)) fail();
    std::istringstream header(line);
    // 外部目标文件设置合理的存储上限，避免错误文件导致无界内存分配。
    if (!(header >> word >> p.slots) || word != "slots" || p.slots < 0 || p.slots > 1000000 || (header >> word)) fail();
    static const std::map<std::string, VMOp> ops = {
        {"PUSH", VMOp::Push}, {"LOAD", VMOp::Load}, {"STORE", VMOp::Store},
        {"ADD", VMOp::Add}, {"SUB", VMOp::Sub}, {"MUL", VMOp::Mul}, {"DIV", VMOp::Div},
        {"NEG", VMOp::Neg}, {"NOT", VMOp::Not}, {"LT", VMOp::Lt}, {"GT", VMOp::Gt},
        {"LE", VMOp::Le}, {"GE", VMOp::Ge}, {"EQ", VMOp::Eq}, {"NE", VMOp::Ne},
        {"JMP", VMOp::Jump}, {"JTRUE", VMOp::JumpTrue}, {"RET", VMOp::Return}, {"HALT", VMOp::Halt}};
    while (std::getline(input, line)) {
        ++lineNumber;
        std::istringstream row(line);
        if (!(row >> word)) continue;
        if (word == "symbol") {
            Symbol s{}; std::string type;
            if (!p.code.empty() || !(row >> s.id >> s.name >> type >> s.scope >> s.pos.line >> s.pos.column) ||
                s.id != static_cast<int>(p.symbols.size()) || s.id >= p.slots ||
                (type != "int" && type != "bool") || s.scope < 0 || s.pos.line < 1 || s.pos.column < 1 || (row >> word)) fail();
            s.type = type == "int" ? Type::Int : Type::Bool;
            p.symbols.push_back(s); continue;
        }
        if (word != std::to_string(p.code.size()) + ":") fail();
        if (!(row >> word) || !ops.count(word)) fail();
        VMInstruction i{ops.at(word), 0, {lineNumber, 1}};
        if (i.op == VMOp::Push || i.op == VMOp::Load || i.op == VMOp::Store ||
            i.op == VMOp::Jump || i.op == VMOp::JumpTrue) {
            if (!(row >> i.argument)) fail();
        }
        if (row >> word) {
            if (word != "#" || !(row >> i.pos.line >> i.pos.column) || i.pos.line < 1 || i.pos.column < 1 || (row >> word)) fail();
        }
        p.code.push_back(i);
    }
    if (p.code.empty()) fail();
    for (const auto& i : p.code) {
        if ((i.op == VMOp::Load || i.op == VMOp::Store) && (i.argument < 0 || i.argument >= p.slots)) fail();
        if ((i.op == VMOp::Jump || i.op == VMOp::JumpTrue) &&
            (i.argument < 0 || static_cast<size_t>(i.argument) >= p.code.size())) fail();
        if (i.op == VMOp::Push && (i.argument < INT32_MIN || i.argument > INT32_MAX)) fail();
    }
    return p;
}
}

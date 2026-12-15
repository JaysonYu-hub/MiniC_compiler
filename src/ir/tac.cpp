#include "ir/tac.hpp"

namespace minic {

static Operand constant(int64_t value) {
    return {Operand::Kind::Constant, value};
}

static Operand variable(int symbol) {
    return {Operand::Kind::Variable, symbol};
}

Operand TACGenerator::temp() {
    return {Operand::Kind::Temporary, result_.temporaries++};
}

int TACGenerator::label() {
    return nextLabel_++;
}

void TACGenerator::mark(int target, Position pos) {
    Instruction instruction{Instruction::Kind::Label, pos};
    instruction.target = target;
    result_.code.push_back(instruction);
}

void TACGenerator::jump(int target, Position pos) {
    Instruction instruction{Instruction::Kind::Jump, pos};
    instruction.target = target;
    result_.code.push_back(instruction);
}

void TACGenerator::move(Operand destination, Operand source, Position pos) {
    Instruction instruction{Instruction::Kind::Move, pos};
    instruction.destination = destination;
    instruction.left = source;
    result_.code.push_back(instruction);
}

Operand TACGenerator::expression(const ExprAST& expressionNode) {
    if (const auto* literal = dynamic_cast<const PrimaryExprAST*>(&expressionNode)) {
        return constant(literal->value);
    }

    if (const auto* name = dynamic_cast<const LValAST*>(&expressionNode)) {
        return variable(name->symbol);
    }

    if (const auto* unary = dynamic_cast<const UnaryExprAST*>(&expressionNode)) {
        const auto operand = expression(*unary->operand);
        const auto result = temp();

        Instruction instruction{Instruction::Kind::Unary, unary->pos};
        instruction.destination = result;
        instruction.left = operand;
        instruction.op = unary->op;
        result_.code.push_back(instruction);
        return result;
    }

    if (const auto* binary = dynamic_cast<const BinaryExprAST*>(&expressionNode)) {
        const auto left = expression(*binary->left);
        const auto result = temp();

        if (binary->op == Op::And || binary->op == Op::Or) {
            const int rhsLabel = label();
            const int endLabel = label();
            const bool isAnd = binary->op == Op::And;
            move(result, constant(isAnd ? 0 : 1), binary->pos);

            Instruction branch{Instruction::Kind::Branch, binary->pos};
            branch.left = left;
            branch.target = isAnd ? rhsLabel : endLabel;
            branch.alternative = isAnd ? endLabel : rhsLabel;
            result_.code.push_back(branch);

            mark(rhsLabel, binary->pos);
            // 右侧的指令必须生成在 rhs 块中，否则短路的右侧也会执行。
            const auto right = expression(*binary->right);
            move(result, right, binary->pos);
            mark(endLabel, binary->pos);
        } else {
            const auto right = expression(*binary->right);
            Instruction instruction{Instruction::Kind::Binary, binary->pos};
            instruction.destination = result;
            instruction.left = left;
            instruction.right = right;
            instruction.op = binary->op;
            result_.code.push_back(instruction);
        }
        return result;
    }

    throw std::logic_error("unsupported expression AST in TAC generation");
}

void TACGenerator::statement(const StmtAST& statementNode) {
    if (const auto* block = dynamic_cast<const BlockAST*>(&statementNode)) {
        for (const auto& item : block->items) {
            statement(*item);
        }
        return;
    }

    if (const auto* declaration = dynamic_cast<const VarDeclAST*>(&statementNode)) {
        for (const auto& definition : declaration->var_defs) {
            if (definition->init_val != nullptr) {
                const auto initialValue = expression(*definition->init_val);
                move(variable(definition->symbol), initialValue, definition->pos);
            }
        }
        return;
    }

    if (const auto* assignment = dynamic_cast<const AssignAST*>(&statementNode)) {
        const auto value = expression(*assignment->exp);
        move(variable(assignment->lval->symbol), value, assignment->pos);
        return;
    }

    if (const auto* branch = dynamic_cast<const IfElseAST*>(&statementNode)) {
        const auto condition = expression(*branch->condition);
        const int thenLabel = label();
        const int elseLabel = label();
        const int endLabel = label();

        Instruction instruction{Instruction::Kind::Branch, branch->pos};
        instruction.left = condition;
        instruction.target = thenLabel;
        instruction.alternative = elseLabel;
        result_.code.push_back(instruction);

        mark(thenLabel, branch->pos);
        statement(*branch->then_stmt);
        jump(endLabel, branch->pos);

        mark(elseLabel, branch->pos);
        if (branch->else_stmt != nullptr) {
            statement(*branch->else_stmt);
        }
        mark(endLabel, branch->pos);
        return;
    }

    if (const auto* loop = dynamic_cast<const WhileAST*>(&statementNode)) {
        const int headLabel = label();
        const int bodyLabel = label();
        const int endLabel = label();

        // 条件计算在循环头之后，每次回边跳转都会重新计算条件。
        mark(headLabel, loop->pos);
        const auto condition = expression(*loop->condition);
        Instruction instruction{Instruction::Kind::Branch, loop->pos};
        instruction.left = condition;
        instruction.target = bodyLabel;
        instruction.alternative = endLabel;
        result_.code.push_back(instruction);

        mark(bodyLabel, loop->pos);
        statement(*loop->body);
        jump(headLabel, loop->pos);
        mark(endLabel, loop->pos);
        return;
    }

    if (const auto* returnStatement = dynamic_cast<const ReturnAST*>(&statementNode)) {
        const auto value = expression(*returnStatement->exp);
        Instruction instruction{Instruction::Kind::Return, returnStatement->pos};
        instruction.left = value;
        result_.code.push_back(instruction);
        return;
    }

    if (dynamic_cast<const EmptyStmtAST*>(&statementNode) != nullptr) {
        return;
    }

    throw std::logic_error("unsupported statement AST in TAC generation");
}

TACProgram TACGenerator::generate(const Program& program, const SemanticResult& symbols) {
    result_ = {};
    nextLabel_ = 0;
    result_.symbols = symbols.symbols;

    statement(*program.root);
    return std::move(result_);
}

static std::string operand(Operand value) {
    if (value.kind == Operand::Kind::Constant) {
        return std::to_string(value.value);
    }
    const std::string prefix = value.kind == Operand::Kind::Variable ? "v" : "t";
    return prefix + std::to_string(value.value);
}

void printTACInstruction(const Instruction& instruction, std::ostream& out) {
    switch (instruction.kind) {
    case Instruction::Kind::Move:
        out << operand(instruction.destination) << " = " << operand(instruction.left);
        break;
    case Instruction::Kind::Unary:
        out << operand(instruction.destination) << " = " << opName(instruction.op)
            << ' ' << operand(instruction.left);
        break;
    case Instruction::Kind::Binary:
        out << operand(instruction.destination) << " = " << operand(instruction.left)
            << ' ' << opName(instruction.op) << ' ' << operand(instruction.right);
        break;
    case Instruction::Kind::Label:
        out << "Label L" << instruction.target;
        break;
    case Instruction::Kind::Jump:
        out << "Jmp L" << instruction.target;
        break;
    case Instruction::Kind::Branch:
        out << "Cjmp (" << operand(instruction.left) << ", L" << instruction.target
            << ", L" << instruction.alternative << ')';
        break;
    case Instruction::Kind::Return:
        out << "Return " << operand(instruction.left);
        break;
    }
    out << '\n';
}

void printTAC(const TACProgram& program, std::ostream& out) {
    for (const auto& instruction : program.code) {
        printTACInstruction(instruction, out);
    }
}

} // namespace minic

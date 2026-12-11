#include "semantic/semantic.hpp"

namespace minic {

void SemanticAnalyzer::require(Type actual, Type expected, Position pos,
                               const std::string& context) const {
    if (actual != expected) {
        throw Diagnostic("semantic", pos,
            context + ": expected " + typeName(expected) + ", got " + typeName(actual));
    }
}

int SemanticAnalyzer::lookup(const std::string& name, Position pos) const {
    for (auto scope = scopes_.rbegin(); scope != scopes_.rend(); ++scope) {
        auto found = scope->names.find(name);
        if (found != scope->names.end()) {
            return found->second;
        }
    }
    throw Diagnostic("semantic", pos, "undeclared variable '" + name + "'");
}

Type SemanticAnalyzer::expression(ExprAST& expressionNode) {
    // 每种节点使用自己的字段；类型检查仍在分析器中，不放进 AST::Dump。
    if (auto* literal = dynamic_cast<PrimaryExprAST*>(&expressionNode)) {
        return literal->type;
    }

    if (auto* variable = dynamic_cast<LValAST*>(&expressionNode)) {
        variable->symbol = lookup(variable->name, variable->pos);
        if (!initialized_.count(variable->symbol)) {
            throw Diagnostic("semantic", variable->pos,
                "variable '" + variable->name + "' may be uninitialized");
        }
        variable->type = result_.symbols.at(variable->symbol).type;
        return variable->type;
    }

    if (auto* unary = dynamic_cast<UnaryExprAST*>(&expressionNode)) {
        const Type operandType = expression(*unary->operand);
        const Type expected = unary->op == Op::Not ? Type::Bool : Type::Int;
        require(operandType, expected, unary->pos, "unary operand");
        unary->type = expected;
        return unary->type;
    }

    if (auto* binary = dynamic_cast<BinaryExprAST*>(&expressionNode)) {
        const Type leftType = expression(*binary->left);
        const Type rightType = expression(*binary->right);

        if (binary->op == Op::Equal || binary->op == Op::NotEqual) {
            require(rightType, leftType, binary->pos, "equality operands");
            binary->type = Type::Bool;
            return binary->type;
        }

        const bool logical = binary->op == Op::And || binary->op == Op::Or;
        const Type expected = logical ? Type::Bool : Type::Int;
        require(leftType, expected, binary->pos, "left operand");
        require(rightType, expected, binary->pos, "right operand");

        const bool comparison =
            binary->op == Op::Less || binary->op == Op::Greater ||
            binary->op == Op::LessEqual || binary->op == Op::GreaterEqual;
        binary->type = (logical || comparison) ? Type::Bool : Type::Int;
        return binary->type;
    }

    throw std::logic_error("unsupported expression AST in semantic analysis");
}

void SemanticAnalyzer::statement(StmtAST& statementNode) {
    if (auto* block = dynamic_cast<BlockAST*>(&statementNode)) {
        scopes_.push_back({nextScope_++, {}});
        for (auto& item : block->items) {
            statement(*item);
        }
        for (const auto& entry : scopes_.back().names) {
            initialized_.erase(entry.second);
        }
        scopes_.pop_back();
        return;
    }

    if (auto* declaration = dynamic_cast<VarDeclAST*>(&statementNode)) {
        for (auto& definition : declaration->var_defs) {
            auto& scope = scopes_.back();
            if (scope.names.count(definition->name)) {
                throw Diagnostic("semantic", definition->pos,
                    "duplicate declaration of '" + definition->name + "'");
            }

            definition->symbol = static_cast<int>(result_.symbols.size());
            scope.names.emplace(definition->name, definition->symbol);
            result_.symbols.push_back({
                definition->symbol, definition->name, declaration->declaredType,
                scope.id, definition->pos
            });

            // 先登记声明再检查初值，使 int x = x; 被判为读取未初始化变量。
            if (definition->init_val != nullptr) {
                const Type initialType = expression(*definition->init_val);
                require(initialType, declaration->declaredType, definition->pos, "initializer");
                initialized_.insert(definition->symbol);
            }
        }
        return;
    }

    if (auto* assignment = dynamic_cast<AssignAST*>(&statementNode)) {
        auto& target = *assignment->lval;
        target.symbol = lookup(target.name, target.pos);
        target.type = result_.symbols.at(target.symbol).type;

        // 赋值左侧不是一次读取，不调用 expression(target) 的初始化检查。
        const Type valueType = expression(*assignment->exp);
        require(valueType, target.type, assignment->pos, "assignment");
        initialized_.insert(target.symbol);
        return;
    }

    if (auto* branch = dynamic_cast<IfElseAST*>(&statementNode)) {
        require(expression(*branch->condition), Type::Bool, branch->condition->pos, "if condition");
        const auto before = initialized_;

        statement(*branch->then_stmt);
        const auto thenState = initialized_;

        initialized_ = before;
        if (branch->else_stmt != nullptr) {
            statement(*branch->else_stmt);
        }

        // 汇合点只有两条路径都赋值的变量，才算确定初始化。
        for (auto item = initialized_.begin(); item != initialized_.end();) {
            if (!thenState.count(*item)) {
                item = initialized_.erase(item);
            } else {
                ++item;
            }
        }
        return;
    }

    if (auto* loop = dynamic_cast<WhileAST*>(&statementNode)) {
        require(expression(*loop->condition), Type::Bool, loop->condition->pos, "while condition");
        const auto before = initialized_;
        statement(*loop->body);
        // while 可能执行零次，循环体中的新增赋值不传播到循环之后。
        initialized_ = before;
        return;
    }

    if (auto* returnStatement = dynamic_cast<ReturnAST*>(&statementNode)) {
        if (!hasMain_) {
            throw Diagnostic("semantic", returnStatement->pos, "return requires int main()");
        }
        require(expression(*returnStatement->exp), Type::Int,
                returnStatement->pos, "return value");
        return;
    }

    if (dynamic_cast<EmptyStmtAST*>(&statementNode) != nullptr) {
        return;
    }

    throw std::logic_error("unsupported statement AST in semantic analysis");
}

SemanticResult SemanticAnalyzer::analyze(Program& program) {
    scopes_.clear();
    initialized_.clear();
    result_.symbols.clear();
    nextScope_ = 0;
    hasMain_ = program.hasMain;

    statement(*program.root);
    return std::move(result_);
}

void printSymbols(const SemanticResult& result, std::ostream& out) {
    out << "id name type scope declaration\n";
    for (const auto& symbol : result.symbols) {
        out << 'v' << symbol.id << ' ' << symbol.name << ' ' << typeName(symbol.type)
            << ' ' << symbol.scope << ' ' << symbol.pos.line << ':' << symbol.pos.column << '\n';
    }
    out << "semantic check: passed\n";
}

} // namespace minic

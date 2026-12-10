#include "semantic/semantic.hpp"
namespace minic {
void SemanticAnalyzer::require(Type actual, Type expected, Position p, const std::string& context) const {
    if (actual != expected)
        throw Diagnostic("semantic", p, context + ": expected " + typeName(expected) + ", got " + typeName(actual));
}
int SemanticAnalyzer::lookup(const std::string& name, Position p) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->names.find(name);
        if (found != it->names.end()) return found->second;
    }
    throw Diagnostic("semantic", p, "undeclared variable '" + name + "'");
}
Type SemanticAnalyzer::expression(Expr& e) {
    if (e.kind == Expr::Kind::Literal) return e.type;
    if (e.kind == Expr::Kind::Name) {
        e.symbol = lookup(e.name, e.pos);
        if (!initialized_.count(e.symbol))
            throw Diagnostic("semantic", e.pos, "variable '" + e.name + "' may be uninitialized");
        return e.type = result_.symbols.at(e.symbol).type;
    }
    const Type left = expression(*e.left);
    if (e.kind == Expr::Kind::Unary) {
        const Type expected = e.op == Op::Not ? Type::Bool : Type::Int;
        require(left, expected, e.pos, "unary operand");
        return e.type = expected;
    }
    const Type right = expression(*e.right);
    if (e.op == Op::Equal || e.op == Op::NotEqual) {
        require(right, left, e.pos, "equality operands"); return e.type = Type::Bool;
    }
    const bool logical = e.op == Op::And || e.op == Op::Or;
    const Type expected = logical ? Type::Bool : Type::Int;
    require(left, expected, e.pos, "left operand");
    require(right, expected, e.pos, "right operand");
    const bool comparison = e.op == Op::Less || e.op == Op::Greater ||
        e.op == Op::LessEqual || e.op == Op::GreaterEqual;
    return e.type = (logical || comparison) ? Type::Bool : Type::Int;
}
void SemanticAnalyzer::statement(Stmt& s) {
    switch (s.kind) {
    case Stmt::Kind::Block: {
        scopes_.push_back({nextScope_++, {}});
        for (auto& item : s.items) statement(*item);
        for (const auto& entry : scopes_.back().names) initialized_.erase(entry.second);
        scopes_.pop_back(); break;
    }
    case Stmt::Kind::Decl:
        for (auto& b : s.bindings) {
            auto& scope = scopes_.back();
            if (scope.names.count(b.name))
                throw Diagnostic("semantic", b.pos, "duplicate declaration of '" + b.name + "'");
            b.symbol = static_cast<int>(result_.symbols.size());
            scope.names.emplace(b.name, b.symbol);
            result_.symbols.push_back({b.symbol, b.name, s.declaredType, scope.id, b.pos});
            // 先登记声明再检查初值，使 int x = x; 被判为读取未初始化变量。
            if (b.initializer) {
                require(expression(*b.initializer), s.declaredType, b.pos, "initializer");
                initialized_.insert(b.symbol);
            }
        }
        break;
    case Stmt::Kind::Assign:
        s.symbol = lookup(s.name, s.pos);
        require(expression(*s.expression), result_.symbols.at(s.symbol).type, s.pos, "assignment");
        initialized_.insert(s.symbol); break;
    case Stmt::Kind::If: {
        require(expression(*s.expression), Type::Bool, s.expression->pos, "if condition");
        const auto before = initialized_;
        statement(*s.body);
        const auto thenState = initialized_;
        initialized_ = before;
        if (s.alternative) statement(*s.alternative);
        // 汇合点只有两条路径均赋值的变量，才被视作确定初始化。
        for (auto it = initialized_.begin(); it != initialized_.end();) {
            if (!thenState.count(*it)) it = initialized_.erase(it); else ++it;
        }
        break;
    }
    case Stmt::Kind::While: {
        require(expression(*s.expression), Type::Bool, s.expression->pos, "while condition");
        const auto before = initialized_;
        statement(*s.body);
        initialized_ = before; // while 可能执行零次，循环内赋值不保证循环后可读。
        break;
    }
    case Stmt::Kind::Return:
        if (!hasMain_) throw Diagnostic("semantic", s.pos, "return requires int main()");
        require(expression(*s.expression), Type::Int, s.pos, "return value"); break;
    case Stmt::Kind::Empty: break;
    }
}
SemanticResult SemanticAnalyzer::analyze(Program& p) {
    scopes_.clear(); initialized_.clear(); result_.symbols.clear(); nextScope_ = 0;
    hasMain_ = p.hasMain; statement(*p.root); return std::move(result_);
}
void printSymbols(const SemanticResult& r, std::ostream& out) {
    out << "id name type scope declaration\n";
    for (const auto& s : r.symbols)
        out << 'v' << s.id << ' ' << s.name << ' ' << typeName(s.type) << ' '
            << s.scope << ' ' << s.pos.line << ':' << s.pos.column << '\n';
    out << "semantic check: passed\n";
}
}

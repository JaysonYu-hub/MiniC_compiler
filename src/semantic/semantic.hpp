#pragma once
#include "ast/ast.hpp"
#include <unordered_map>
#include <unordered_set>
namespace minic {
struct Symbol { int id; std::string name; Type type; int scope; Position pos; };
struct SemanticResult { std::vector<Symbol> symbols; };
class SemanticAnalyzer {
    struct Scope { int id; std::unordered_map<std::string, int> names; };
    std::vector<Scope> scopes_;
    std::unordered_set<int> initialized_;
    SemanticResult result_;
    int nextScope_ = 0;
    bool hasMain_ = false;
    int lookup(const std::string& name, Position pos) const;
    Type expression(ExprAST& expression);
    void statement(StmtAST& statement);
    void require(Type actual, Type expected, Position p, const std::string& context) const;
public:
    SemanticResult analyze(Program& p);
};
void printSymbols(const SemanticResult& result, std::ostream& out);
}

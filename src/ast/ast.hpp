#pragma once
#include "common/source.hpp"
#include <cstdint>
#include <memory>
#include <ostream>
#include <vector>
namespace minic {
enum class Type { Unknown, Int, Bool };
const char* typeName(Type type);
enum class Op { Plus, Minus, Multiply, Divide, Less, Greater, LessEqual, GreaterEqual,
                Equal, NotEqual, And, Or, Not };
const char* opName(Op op);
struct Expr {
    enum class Kind { Literal, Name, Unary, Binary } kind;
    Position pos;
    Type type = Type::Unknown;
    int64_t value = 0;
    std::string name;
    int symbol = -1;
    Op op = Op::Plus;
    std::unique_ptr<Expr> left, right;
    Expr(Kind k, Position p) : kind(k), pos(p) {}
};
using ExprPtr = std::unique_ptr<Expr>;
struct Binding {
    std::string name;
    Position pos;
    ExprPtr initializer;
    int symbol = -1;
};
struct Stmt {
    enum class Kind { Block, Decl, Assign, If, While, Empty, Return } kind;
    Position pos;
    Type declaredType = Type::Unknown;
    std::vector<Binding> bindings;
    std::string name;
    int symbol = -1;
    ExprPtr expression;
    std::vector<std::unique_ptr<Stmt>> items;
    std::unique_ptr<Stmt> body, alternative;
    Stmt(Kind k, Position p) : kind(k), pos(p) {}
};
using StmtPtr = std::unique_ptr<Stmt>;
struct Program { StmtPtr root; bool hasMain = false; };
ExprPtr literal(Position pos, int64_t value, Type type);
ExprPtr unary(Position pos, Op op, ExprPtr operand);
ExprPtr binary(Position pos, Op op, ExprPtr left, ExprPtr right);
void printAST(const Program& program, std::ostream& out);
}

#pragma once

#include "common/source.hpp"
#include <cstdint>
#include <memory>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace minic {

enum class Type { Unknown, Int, Bool };
const char* typeName(Type type);

enum class Op {
    Plus, Minus, Multiply, Divide,
    Less, Greater, LessEqual, GreaterEqual,
    Equal, NotEqual, And, Or, Not
};
const char* opName(Op op);

// 基类只保存所有节点共有的位置和树形输出接口。
// 与课程旧版不同：Dump 不生成 IR，也不修改符号表。
class BaseAST {
public:
    Position pos;

    explicit BaseAST(Position position) : pos(position) {}
    virtual ~BaseAST() = default;
    virtual void Dump(std::ostream& out, int depth = 0) const = 0;
};

class ExprAST : public BaseAST {
public:
    // 语义分析填写表达式类型；字面量在构造时即可确定类型。
    Type type = Type::Unknown;

    explicit ExprAST(Position position) : BaseAST(position) {}
};

class StmtAST : public BaseAST {
public:
    explicit StmtAST(Position position) : BaseAST(position) {}
};

class PrimaryExprAST : public ExprAST {
public:
    int64_t value;

    PrimaryExprAST(int64_t number, Type valueType, Position position)
        : ExprAST(position), value(number) {
        type = valueType;
    }

    void Dump(std::ostream& out, int depth = 0) const override;
};

class LValAST : public ExprAST {
public:
    std::string name;
    int symbol = -1; // 由独立语义分析器绑定，解析时不查符号表。

    LValAST(const std::string& identifier, Position position)
        : ExprAST(position), name(identifier) {}

    void Dump(std::ostream& out, int depth = 0) const override;
};

class UnaryExprAST : public ExprAST {
public:
    std::unique_ptr<ExprAST> operand;
    Op op;

    UnaryExprAST(std::unique_ptr<ExprAST> expression, Op operation, Position position)
        : ExprAST(position), operand(std::move(expression)), op(operation) {}

    void Dump(std::ostream& out, int depth = 0) const override;
};

class BinaryExprAST : public ExprAST {
public:
    std::unique_ptr<ExprAST> left;
    std::unique_ptr<ExprAST> right;
    Op op;

    BinaryExprAST(std::unique_ptr<ExprAST> lhs, std::unique_ptr<ExprAST> rhs,
                  Op operation, Position position)
        : ExprAST(position), left(std::move(lhs)), right(std::move(rhs)), op(operation) {}

    void Dump(std::ostream& out, int depth = 0) const override;
};

// 一个 VarDefAST 表示一个变量，VarDeclAST 表示一整条声明。
// 例如 int a = 1, b = 2; 有一个 VarDeclAST 和两个 VarDefAST。
class VarDefAST : public BaseAST {
public:
    std::string name;
    std::unique_ptr<ExprAST> init_val;
    int symbol = -1;

    VarDefAST(const std::string& identifier, std::unique_ptr<ExprAST> initializer,
              Position position)
        : BaseAST(position), name(identifier), init_val(std::move(initializer)) {}

    void Dump(std::ostream& out, int depth = 0) const override;
};

class VarDeclAST : public StmtAST {
public:
    Type declaredType;
    std::vector<std::unique_ptr<VarDefAST>> var_defs;

    VarDeclAST(Type declarationType, std::vector<std::unique_ptr<VarDefAST>> definitions,
               Position position)
        : StmtAST(position), declaredType(declarationType),
          var_defs(std::move(definitions)) {}

    void Dump(std::ostream& out, int depth = 0) const override;
};

class BlockAST : public StmtAST {
public:
    std::vector<std::unique_ptr<StmtAST>> items;

    BlockAST(std::vector<std::unique_ptr<StmtAST>> statements, Position position)
        : StmtAST(position), items(std::move(statements)) {}

    void Dump(std::ostream& out, int depth = 0) const override;
};

class AssignAST : public StmtAST {
public:
    std::unique_ptr<LValAST> lval;
    std::unique_ptr<ExprAST> exp;

    AssignAST(std::unique_ptr<LValAST> target, std::unique_ptr<ExprAST> expression,
              Position position)
        : StmtAST(position), lval(std::move(target)), exp(std::move(expression)) {}

    void Dump(std::ostream& out, int depth = 0) const override;
};

class IfElseAST : public StmtAST {
public:
    std::unique_ptr<ExprAST> condition;
    std::unique_ptr<StmtAST> then_stmt;
    std::unique_ptr<StmtAST> else_stmt; // 没有 else 时为空。

    IfElseAST(std::unique_ptr<ExprAST> expression, std::unique_ptr<StmtAST> thenBranch,
              std::unique_ptr<StmtAST> elseBranch, Position position)
        : StmtAST(position), condition(std::move(expression)),
          then_stmt(std::move(thenBranch)), else_stmt(std::move(elseBranch)) {}

    void Dump(std::ostream& out, int depth = 0) const override;
};

class WhileAST : public StmtAST {
public:
    std::unique_ptr<ExprAST> condition;
    std::unique_ptr<StmtAST> body;

    WhileAST(std::unique_ptr<ExprAST> expression, std::unique_ptr<StmtAST> statement,
             Position position)
        : StmtAST(position), condition(std::move(expression)), body(std::move(statement)) {}

    void Dump(std::ostream& out, int depth = 0) const override;
};

class ReturnAST : public StmtAST {
public:
    std::unique_ptr<ExprAST> exp;

    ReturnAST(std::unique_ptr<ExprAST> expression, Position position)
        : StmtAST(position), exp(std::move(expression)) {}

    void Dump(std::ostream& out, int depth = 0) const override;
};

class EmptyStmtAST : public StmtAST {
public:
    explicit EmptyStmtAST(Position position) : StmtAST(position) {}
    void Dump(std::ostream& out, int depth = 0) const override;
};

struct Program {
    std::unique_ptr<BlockAST> root;
    bool hasMain = false;
};

void printAST(const Program& program, std::ostream& out);

} // namespace minic

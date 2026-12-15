#include "parser/driver.hpp"
#include "ir/cfg.hpp"
#include "vm/vm.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace minic;
static void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

static void testCFG() {
    check(buildCFG({}).blocks.empty(), "empty TAC must have no blocks");
    using Kind = Instruction::Kind;
    Instruction branch{Kind::Branch, {2, 1}};
    branch.target = 7;
    branch.alternative = 7;
    Instruction label{Kind::Label, {3, 1}};
    label.target = 7;
    Instruction ret{Kind::Return, {4, 1}};
    Instruction move{Kind::Move, {5, 1}};
    TACProgram tac;
    tac.code = {branch, label, ret, move};

    const auto graph = buildCFG(tac);
    check(graph.blocks.size() == 3, "CFG must split after branch and return");
    check(graph.blocks[1].begin == 1 && graph.blocks[1].end == 3, "CFG block range");
    const auto& successors = graph.blocks[0].successors;
    check(successors.size() == 2 && successors[0].block == 1 && successors[1].block == 1 &&
          successors[0].kind == EdgeKind::True && successors[1].kind == EdgeKind::False,
          "true and false edges must survive a shared destination");
    const auto& predecessors = graph.blocks[1].predecessors;
    check(predecessors.size() == 2 && predecessors[0].block == 0 && predecessors[1].block == 0,
          "CFG reverse edges");
    check(graph.blocks[1].successors.empty() && graph.blocks[2].predecessors.empty(),
          "return must not fall through");

    auto expectError = [&](const char* message) {
        try {
            buildCFG(tac);
        } catch (const Diagnostic& error) {
            check(error.stage == "cfg" && std::string(error.what()).find(message) != std::string::npos,
                  "wrong CFG diagnostic");
            return;
        }
        throw std::runtime_error("invalid TAC accepted by CFG");
    };
    tac.code.push_back(label);
    expectError("duplicate label L7");
    tac.code.pop_back();
    tac.code[0].alternative = 99;
    expectError("undefined label L99");
}

int main() {
    try {
        testCFG();
        // 同一进程先发生词法错误，再扫描新输入，不能保留旧的 COMMENT 状态。
        bool rejected = false;
        try { lex("/* unfinished"); } catch (const Diagnostic&) { rejected = true; }
        check(rejected, "unterminated comment accepted");
        auto tokens = lex("int x=1;");
        check(tokens.front().kind == TokenKind::Int, "scanner did not reset");
        check(tokens.front().value.pos.line == 1, "scanner location did not reset");
        auto program = parse(tokens);
        check(program.root->items.size() == 1, "parser block structure");
        auto* declaration = dynamic_cast<VarDeclAST*>(program.root->items[0].get());
        check(declaration != nullptr, "declaration must use VarDeclAST");
        check(declaration->var_defs.size() == 1, "VarDefAST list");
        check(dynamic_cast<PrimaryExprAST*>(declaration->var_defs[0]->init_val.get()) != nullptr,
              "literal must use PrimaryExprAST");

        auto tree = parse(lex("int x=2+3*4;"));
        auto* treeDecl = dynamic_cast<VarDeclAST*>(tree.root->items[0].get());
        check(treeDecl != nullptr, "expression declaration");
        auto* add = dynamic_cast<BinaryExprAST*>(treeDecl->var_defs[0]->init_val.get());
        check(add != nullptr && add->op == Op::Plus, "addition node");
        auto* multiply = dynamic_cast<BinaryExprAST*>(add->right.get());
        check(multiply != nullptr && multiply->op == Op::Multiply, "multiplication precedence");

        // %union 使用裸指针：反复触发栈清理，再解析正常输入。
        // 在 ASan/LSan 构建下同时检查错误路径的泄漏、重复释放和悬空访问。
        const std::vector<std::string> invalidPrograms = {
            "int x = (1 + 2) * ;",
            "int x=1, y=2, ;",
            "int x=1; {bool b=true; if(b) {x=2;}",
            "int x=1; while(true) if(false) x=;",
            "int main(){int x=1;return (x+);}",
            "int other(){int x=1;}",
            "bool main(){bool b=true;}",
            "int x=1+99999999999999999999;"
        };
        for (int repeat = 0; repeat < 20; ++repeat) {
            for (const auto& source : invalidPrograms) {
                rejected = false;
                try {
                    parse(lex(source));
                } catch (const Diagnostic& error) {
                    rejected = error.stage == "parser";
                }
                check(rejected, "invalid program accepted during parser cleanup test");
            }
            auto recovered = parse(lex("int x=1;"));
            check(recovered.root->items.size() == 1, "parse after previous error");
        }
        SemanticAnalyzer sema;
        auto symbols = sema.analyze(program);
        check(symbols.symbols.size() == 1 && symbols.symbols[0].id == 0, "symbol identity");
        auto second = parse(lex("bool flag=true;"));
        auto secondSymbols = sema.analyze(second);
        check(secondSymbols.symbols[0].id == 0, "semantic analyzer did not reset");
        TACGenerator gen;
        auto tac = gen.generate(program, symbols);
        auto again = gen.generate(program, symbols);
        check(tac.code.size() == again.code.size(), "TAC generator did not reset");

        // 手动构造 TAC 验证后端，不依赖词法、语法或语义层生成指令。
        TACProgram manual;
        manual.temporaries = 1;
        Instruction subtract{Instruction::Kind::Binary, {1, 1}};
        subtract.destination = {Operand::Kind::Temporary, 0};
        subtract.left = {Operand::Kind::Constant, 9};
        subtract.right = {Operand::Kind::Constant, 4};
        subtract.op = Op::Minus;
        manual.code.push_back(subtract);
        Instruction ret{Instruction::Kind::Return, {1, 1}};
        ret.left = subtract.destination; manual.code.push_back(ret);
        auto target = lower(manual);
        check(target.code.front().op == VMOp::Push, "instruction selection");
        check(execute(target).returnValue == 5, "subtraction operand order");
        std::ostringstream saved; printTarget(target, saved);
        std::istringstream loaded(saved.str());
        check(execute(readTarget(loaded)).returnValue == 5, "target round trip");

        // 后端应拒绝不存在的跳转标签。
        TACProgram broken;
        Instruction jump{Instruction::Kind::Jump, {1, 1}}; jump.target = 42;
        broken.code.push_back(jump); rejected = false;
        try { lower(broken); } catch (const std::logic_error&) { rejected = true; }
        check(rejected, "undefined label accepted");

        // VM 可直接接收目标指令，与编译器前面所有阶段解耦。
        VMProgram machine;
        machine.code = {{VMOp::Push, 6, {}}, {VMOp::Push, 7, {}},
                        {VMOp::Mul, 0, {}}, {VMOp::Return, 0, {}}};
        check(execute(machine).returnValue == 42, "standalone VM arithmetic");
        std::cout << "PASS: independent module checks\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n'; return 1;
    }
}

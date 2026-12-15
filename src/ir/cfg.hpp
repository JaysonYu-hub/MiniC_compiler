#pragma once

#include "ir/tac.hpp"
#include <cstddef>

namespace minic {

enum class EdgeKind { Fallthrough, Jump, True, False };

struct CFGEdge {
    std::size_t block; // 在前驱列表中是起点，在后继列表中是终点。
    EdgeKind kind;
};

struct BasicBlock {
    // 半开区间 [begin, end)，引用原 TAC，不复制指令。
    std::size_t begin;
    std::size_t end;
    std::vector<CFGEdge> predecessors;
    std::vector<CFGEdge> successors;
};

struct ControlFlowGraph {
    // 下标就是块编号；非空图的入口是 B0。
    std::vector<BasicBlock> blocks;
};

ControlFlowGraph buildCFG(const TACProgram& program);
void printCFG(const TACProgram& program, const ControlFlowGraph& graph, std::ostream& out);
void printCFGSvg(const TACProgram& program, const ControlFlowGraph& graph, std::ostream& out);

} // namespace minic

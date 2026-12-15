#include "ir/cfg.hpp"

#include <unordered_map>

namespace minic {

static bool endsBlock(Instruction::Kind kind) {
    using Kind = Instruction::Kind;
    return kind == Kind::Jump || kind == Kind::Branch || kind == Kind::Return;
}

ControlFlowGraph buildCFG(const TACProgram& program) {
    ControlFlowGraph graph;
    const auto& code = program.code;
    if (code.empty()) {
        return graph;
    }

    using Kind = Instruction::Kind;
    std::unordered_map<int, std::size_t> labelToBlock;
    std::size_t begin = 0;

    // 从前向后扫描：入口、标签、终结指令之后都是块首。
    // 一个位置同时满足多个条件也只切一次；不可达指令仍保留。
    for (std::size_t i = 0; i < code.size(); ++i) {
        if (i > 0 && (code[i].kind == Kind::Label || endsBlock(code[i - 1].kind))) {
            graph.blocks.push_back({begin, i, {}, {}});
            begin = i;
        }
        if (code[i].kind == Kind::Label) {
            if (!labelToBlock.emplace(code[i].target, graph.blocks.size()).second) {
                throw Diagnostic("cfg", code[i].pos,
                    "duplicate label L" + std::to_string(code[i].target));
            }
        }
    }
    graph.blocks.push_back({begin, code.size(), {}, {}});

    auto addEdge = [&](std::size_t from, std::size_t to, EdgeKind kind) {
        graph.blocks[from].successors.push_back({to, kind});
        graph.blocks[to].predecessors.push_back({from, kind});
    };
    auto resolveLabel = [&](int label, Position pos) {
        const auto found = labelToBlock.find(label);
        if (found == labelToBlock.end()) {
            throw Diagnostic("cfg", pos, "undefined label L" + std::to_string(label));
        }
        return found->second;
    };

    // 只看块尾决定后继。显式跳转或返回后，不能再补顺序落入边。
    for (std::size_t i = 0; i < graph.blocks.size(); ++i) {
        const auto& tail = code[graph.blocks[i].end - 1];
        switch (tail.kind) {
        case Kind::Jump:
            addEdge(i, resolveLabel(tail.target, tail.pos), EdgeKind::Jump);
            break;
        case Kind::Branch:
            addEdge(i, resolveLabel(tail.target, tail.pos), EdgeKind::True);
            addEdge(i, resolveLabel(tail.alternative, tail.pos), EdgeKind::False);
            break;
        case Kind::Return:
            break;
        default:
            if (i + 1 < graph.blocks.size()) {
                addEdge(i, i + 1, EdgeKind::Fallthrough);
            }
            break;
        }
    }
    return graph;
}

static const char* edgeName(EdgeKind kind) {
    switch (kind) {
    case EdgeKind::Fallthrough: return "fallthrough";
    case EdgeKind::Jump: return "jump";
    case EdgeKind::True: return "true";
    case EdgeKind::False: return "false";
    }
    throw std::logic_error("unknown CFG edge kind");
}

static void printEdges(const std::vector<CFGEdge>& edges, std::ostream& out) {
    if (edges.empty()) {
        out << " -";
    }
    for (const auto& edge : edges) {
        out << " B" << edge.block << '(' << edgeName(edge.kind) << ')';
    }
    out << '\n';
}

void printCFG(const TACProgram& program, const ControlFlowGraph& graph, std::ostream& out) {
    if (graph.blocks.empty()) {
        out << "(empty CFG)\n";
        return;
    }
    out << "entry: B0\n";
    for (std::size_t i = 0; i < graph.blocks.size(); ++i) {
        const auto& block = graph.blocks[i];
        out << 'B' << i << " [" << block.begin << ", " << block.end << ")\n";
        for (std::size_t index = block.begin; index < block.end; ++index) {
            out << "  " << index << ": ";
            printTACInstruction(program.code[index], out);
        }
        out << "  pred:";
        printEdges(block.predecessors, out);
        out << "  succ:";
        printEdges(block.successors, out);
    }
}

} // namespace minic

#include "ir/cfg.hpp"

#include <algorithm>
#include <sstream>

namespace minic {
namespace {

struct BlockLayout {
    std::size_t top;
    std::size_t height;
    std::vector<std::string> instructions;
};

const char* edgeName(EdgeKind kind) {
    switch (kind) {
    case EdgeKind::Fallthrough: return "fallthrough";
    case EdgeKind::Jump: return "jump";
    case EdgeKind::True: return "true";
    case EdgeKind::False: return "false";
    }
    throw std::logic_error("unknown CFG edge kind");
}

const char* edgeColor(EdgeKind kind) {
    switch (kind) {
    case EdgeKind::True: return "#15803d";
    case EdgeKind::False: return "#b91c1c";
    case EdgeKind::Jump: return "#1d4ed8";
    case EdgeKind::Fallthrough: return "#475569";
    }
    throw std::logic_error("unknown CFG edge kind");
}

void printXmlText(const std::string& text, std::ostream& out) {
    for (char c : text) {
        switch (c) {
        case '&': out << "&amp;"; break;
        case '<': out << "&lt;"; break;
        case '>': out << "&gt;"; break;
        default: out << c; break;
        }
    }
}

} // namespace

void printCFGSvg(const TACProgram& program, const ControlFlowGraph& graph, std::ostream& out) {
    constexpr std::size_t left = 24, lineHeight = 20, portSpacing = 18;
    std::size_t width = 320;
    std::size_t nextTop = 76;
    std::size_t edgeCount = 0;
    std::vector<BlockLayout> layouts;

    // 块按 TAC 顺序纵向排布；按指令文本长度和出入边数量给块留空间。
    for (std::size_t i = 0; i < graph.blocks.size(); ++i) {
        const auto& block = graph.blocks[i];
        BlockLayout layout{nextTop, 0, {}};
        for (std::size_t index = block.begin; index < block.end; ++index) {
            std::ostringstream instruction;
            instruction << index << ": ";
            printTACInstruction(program.code[index], instruction);
            std::string line = instruction.str();
            line.pop_back(); // 共用的 TAC 打印器会追加换行。
            width = std::max(width, 32 + line.size() * 10);
            layout.instructions.push_back(std::move(line));
        }
        const auto ports = block.predecessors.size() + block.successors.size();
        layout.height = std::max(52 + layout.instructions.size() * lineHeight,
                                 32 + ports * portSpacing);
        nextTop += layout.height + 26;
        edgeCount += block.successors.size();
        layouts.push_back(std::move(layout));
    }

    const std::size_t right = left + width;
    const auto canvasWidth = right + (edgeCount ? 155 + edgeCount * 32 : left);
    const auto canvasHeight = graph.blocks.empty() ? 112 : nextTop;
    out << "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 "
        << canvasWidth << ' ' << canvasHeight << "\" width=\"" << canvasWidth
        << "\" height=\"" << canvasHeight << "\" role=\"img\" aria-label=\"MiniC control flow graph\">\n"
        << "<title>MiniC control flow graph</title>\n"
        << "<defs><marker id=\"arrow\" viewBox=\"0 0 10 10\" refX=\"9\" refY=\"5\" "
        << "markerWidth=\"6\" markerHeight=\"6\" orient=\"auto\">"
        << "<path d=\"M0 0 L10 5 L0 10 Z\" fill=\"#334155\"/></marker></defs>\n"
        << "<rect width=\"100%\" height=\"100%\" fill=\"#f8fafc\"/>\n"
        << "<g font-family=\"monospace\" font-size=\"14\" fill=\"#0f172a\">\n"
        << "<text x=\"24\" y=\"30\" font-size=\"22\" font-weight=\"bold\">MiniC CFG</text>\n";

    if (graph.blocks.empty()) {
        out << "<text x=\"24\" y=\"65\">(empty CFG)</text>\n</g>\n</svg>\n";
        return;
    }
    out << "<text x=\"24\" y=\"55\">Entry: B0 | Blocks: " << graph.blocks.size() << "</text>\n";

    // 每条边占用独立的右侧竖向通道；入边和出边使用不同的端口。
    // 因此回跳与自环也不穿过节点，真假边指向同一块时仍可区分。
    std::vector<std::size_t> nextIncoming(graph.blocks.size(), 0);
    std::size_t lane = 0;
    for (std::size_t i = 0; i < graph.blocks.size(); ++i) {
        const auto& block = graph.blocks[i];
        for (std::size_t j = 0; j < block.successors.size(); ++j) {
            const auto& edge = block.successors[j];
            const auto from = layouts[i].top + 23 + (block.predecessors.size() + j) * portSpacing;
            const auto to = layouts[edge.block].top + 23 + nextIncoming[edge.block]++ * portSpacing;
            const auto bend = right + 128 + lane++ * 32;
            const auto* kind = edgeName(edge.kind);
            const auto* color = edgeColor(edge.kind);
            out << "<g data-from=\"B" << i << "\" data-to=\"B" << edge.block
                << "\" data-kind=\"" << kind << "\">\n"
                << "<title>B" << i << " to B" << edge.block << " (" << kind << ")</title>\n"
                << "<path d=\"M " << right << ' ' << from << " H " << bend
                << " V " << to << " H " << right << "\" fill=\"none\" stroke=\""
                << color << "\" stroke-width=\"1.8\" marker-end=\"url(#arrow)\"/>\n"
                << "<text x=\"" << right + 8 << "\" y=\"" << from - 4
                << "\" fill=\"" << color << "\">" << kind << "</text>\n</g>\n";
        }
    }

    for (std::size_t i = 0; i < graph.blocks.size(); ++i) {
        const auto& block = graph.blocks[i];
        const auto& layout = layouts[i];
        out << "<g id=\"B" << i << "\">\n"
            << "<rect x=\"" << left << "\" y=\"" << layout.top << "\" width=\"" << width
            << "\" height=\"" << layout.height << "\" rx=\"8\" fill=\"white\" stroke=\"#94a3b8\"/>\n"
            << "<text x=\"" << left + 14 << "\" y=\"" << layout.top + 23
            << "\" font-weight=\"bold\">B" << i << " [" << block.begin << ", " << block.end << ")"
            << (i == 0 ? "  (entry)" : "") << "</text>\n";
        for (std::size_t j = 0; j < layout.instructions.size(); ++j) {
            out << "<text x=\"" << left + 14 << "\" y=\"" << layout.top + 46 + j * lineHeight << "\">";
            printXmlText(layout.instructions[j], out);
            out << "</text>\n";
        }
        out << "</g>\n";
    }
    out << "</g>\n</svg>\n";
}

} // namespace minic

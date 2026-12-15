#include "parser/driver.hpp"
#include "ir/cfg.hpp"
#include "vm/vm.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace minic;
static void usage() {
    std::cout << "MiniC teaching compiler\n"
        "Usage: minic [--tokens|--ast|--check|--tac|--cfg|--cfg-svg|--target|--run|--all] file.mc\n"
        "             [--out-dir DIRECTORY] [--max-steps N]\n"
        "       minic --execute program.mvm [--max-steps N]\n"
        "Default: --all. --out-dir saves completed stages as separate files.\n"
        "--cfg-svg writes a standalone SVG to stdout (also 04_cfg.svg with --out-dir).\n";
}
int main(int argc, char** argv) {
    std::string input, directory, mode = "--all";
    size_t stepLimit = 1000000;
    try {
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--help" || arg == "-h") { usage(); return 0; }
            if (arg == "--out-dir" || arg == "--max-steps") {
                if (++i >= argc) throw std::runtime_error("missing value for " + arg);
                if (arg == "--out-dir") directory = argv[i];
                else {
                    const std::string value = argv[i];
                    if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos)
                        throw std::runtime_error("--max-steps requires a positive integer");
                    size_t consumed = 0; const auto n = std::stoull(value, &consumed);
                    if (consumed != value.size() || n == 0 || n > SIZE_MAX)
                        throw std::runtime_error("invalid instruction limit");
                    stepLimit = static_cast<size_t>(n);
                }
            } else if (arg == "--tokens" || arg == "--ast" || arg == "--check" || arg == "--tac" ||
                       arg == "--cfg" || arg == "--cfg-svg" || arg == "--target" || arg == "--run" ||
                       arg == "--all" || arg == "--execute") mode = arg;
            else if (!arg.empty() && arg[0] == '-') throw std::runtime_error("unknown option: " + arg);
            else if (input.empty()) input = arg;
            else throw std::runtime_error("only one input file is supported");
        }
        if (input.empty()) { usage(); return 1; }

        std::ifstream stream(input, std::ios::binary);

        if (!stream) throw std::runtime_error("cannot open input: " + input);

        if (mode == "--execute") {
            if (!directory.empty()) throw std::runtime_error("--execute does not accept --out-dir");
            const auto target = readTarget(stream);
            printResult(target, execute(target, stepLimit), std::cout);
            return 0;
        }

        std::ostringstream source; source << stream.rdbuf();
        if (!directory.empty()) std::filesystem::create_directories(directory);
        auto output = [&](const std::string& stage, const std::string& filename, auto printer) {
            std::ostringstream text; printer(text);
            if (!directory.empty()) {
                auto path = std::filesystem::path(directory) / filename;
                // 不覆盖输入文件或已有结果，防止误选目录以及混用上次运行的产物。
                if (std::filesystem::exists(path)) throw std::runtime_error("output already exists: " + path.string());
                std::ofstream file(path);
                if (!file || !(file << text.str())) throw std::runtime_error("cannot write output: " + path.string());
            }
            if (mode == "--all" || mode == stage) {
                // SVG 的 stdout 必须是完整的 XML 文档，不能加终端阶段标题。
                if (stage != "--cfg-svg") std::cout << "== " << stage.substr(2) << " ==\n";
                std::cout << text.str();
            }
        };
        auto tokens = lex(source.str());
        output("--tokens", "01_tokens.txt", [&](auto& out) { printTokens(tokens, out); });
        if (mode == "--tokens") return 0;
        auto program = parse(tokens);
        output("--ast", "02_ast.txt", [&](auto& out) { printAST(program, out); });
        if (mode == "--ast") return 0;
        auto symbols = SemanticAnalyzer{}.analyze(program);
        output("--check", "03_symbols.txt", [&](auto& out) { printSymbols(symbols, out); });
        if (mode == "--check") return 0;
        auto tac = TACGenerator{}.generate(program, symbols);
        output("--tac", "04_tac.txt", [&](auto& out) { printTAC(tac, out); });
        if (mode == "--tac") return 0;
        if (mode == "--cfg") {
            const auto graph = buildCFG(tac);
            output("--cfg", "04_cfg.txt", [&](auto& out) { printCFG(tac, graph, out); });
            return 0; // CFG 是分析结果，不进入目标代码生成或执行。
        }
        if (mode == "--cfg-svg") {
            const auto graph = buildCFG(tac);
            output("--cfg-svg", "04_cfg.svg", [&](auto& out) { printCFGSvg(tac, graph, out); });
            return 0;
        }
        auto target = lower(tac);
        output("--target", "05_target.mvm", [&](auto& out) { printTarget(target, out); });
        if (mode == "--target") return 0;
        const auto result = execute(target, stepLimit);
        output("--run", "06_result.txt", [&](auto& out) { printResult(target, result, out); });
        return 0;
    } catch (const Diagnostic& e) {
        std::cerr << input << ':' << e.pos.line << ':' << e.pos.column << ": " << e.stage << " error: " << e.what() << '\n';
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "driver error: " << e.what() << '\n'; return 1;
    }
}

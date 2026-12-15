# MiniC 课程设计编译器

本项目从个人 PKU_course_compiler 课程实现中迁移表达式分层文法、AST 所有权管理和控制流生成思路，重新划分语义检查、中间代码与目标代码模块。使用 C++17、Flex、Bison，不依赖 Koopa 库，不引入比赛项目的 SSA 和优化后端。

```text
源码 → Token → AST → 语义检查/符号表 → TAC → 栈式 VM 指令 → 执行结果
```

## 构建

已在本机 WSL 的 `Ubuntu-22.04-G` 中构建。依赖：C++17 编译器、CMake、Flex、Bison 3.0+；测试需要 Python 3。

```bash
cd /mnt/g/PKU_build/MiniC_compiler
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

Windows PowerShell 可以这样调用：

```powershell
wsl -d Ubuntu-22.04-G -- bash -lc 'cd /mnt/g/PKU_build/MiniC_compiler && ./build/minic --all tests/examples/03_loop.mc'
```

## 使用

```bash
./build/minic --tokens tests/examples/01_arithmetic.mc
./build/minic --ast tests/examples/01_arithmetic.mc
./build/minic --check tests/examples/02_branch.mc
./build/minic --tac tests/examples/03_loop.mc
./build/minic --cfg tests/examples/03_loop.mc
./build/minic --cfg-svg tests/examples/03_loop.mc > cfg.svg
./build/minic --target tests/examples/03_loop.mc
./build/minic --run tests/examples/03_loop.mc
./build/minic --all tests/examples/03_loop.mc --out-dir out/loop-demo
./build/minic --execute out/loop-demo/05_target.mvm
```

默认模式为 `--all`。单阶段选项执行其必要的前置阶段，但只在终端展示指定阶段。`--out-dir` 将已完成的各阶段结果依次保存；已有同名文件会报错，不会覆盖。重复演示请换一个输出子目录。

输出文件：`01_tokens.txt`、`02_ast.txt`、`03_symbols.txt`、`04_tac.txt`、`05_target.mvm`、`06_result.txt`。编译失败时保留已完成的前置结果，不生成后续结果。目标文件可通过 `--execute` 独立执行，不必重新解析源程序。

编译器成功退出码为 0，诊断失败为 1。MiniC 的 `return` 值作为结果打印，不用作宿主编译器进程退出码。VM 默认最多执行 1000000 条指令，可用 `--max-steps N` 调整；这是本地执行器的安全措施，不影响编译，也不跳过测试或伪造结果。

`--cfg` 在 TAC 之后打印基本块、前驱和后继；`--cfg-svg` 将同一张 CFG 导出为浏览器可打开的 SVG，无需 Graphviz。搭配 `--out-dir` 分别保存 `04_cfg.txt` 和 `04_cfg.svg`。两者都不生成或执行目标指令，`--all` 保持不变。见 [CFG 设计与演示](docs/10_基本块与CFG.md)。

## 支持范围

- 十进制整数、`int`、`bool`、`true`、`false`。
- 变量声明、可选初值、逗号分隔声明、赋值、嵌套块和变量遮蔽。
- `+ - * /`、关系比较、相等比较、`&& || !`，以及一元正负号。
- `if`、`if-else`、`while`，逻辑短路。
- 裸语句程序；额外兼容单个 `int main() { ... }` 和整数 `return`。
- 词法/语法/语义/运行时错误定位。

尚不支持：数组、一般函数调用、浮点、const、break/continue、输入输出函数、SSA、优化 Pass。完整语言约定见 [LANGUAGE.md](LANGUAGE.md)。这些不是尚未接通的占位功能，而是当前版本明确排除的范围。

## 模块

| 路径 | 职责 |
| --- | --- |
| `src/common` | 源码位置和统一诊断异常 |
| `src/lexer` | Flex 规则、Token 集合和位置维护 |
| `src/parser` | Bison 文法与 Token 适配层 |
| `src/ast` | AST 数据结构与树形输出 |
| `src/semantic` | 作用域、符号绑定、类型及确定初始化检查 |
| `src/ir` | 结构化 TAC、短路控制流、TAC 输出 |
| `src/backend` | 存储槽映射、指令选择、跳转回填、目标文件读写 |
| `src/vm` | 操作数栈、PC、存储、运行时检查 |

每个模块提供独立接口，驱动层按顺序组合。Flex 扫描入口使用一次编译任务内的状态指针，当前不支持多线程并发扫描。

AST 采用课程风格的 `BaseAST` 继承体系，语法文件使用 `%union`、`Exp/AddExp/MulExp` 和显式节点构造。语义分析与 TAC 仍是独立模块；节点的 `Dump()` 只展示树。对应调整见 [AST 与文法重构说明](docs/09_AST与文法课程风格重构.md)。

## 示例和学习文档

三个示例在 `tests/examples`，分别展示算术与布尔表达式、分支与遮蔽、循环与短路。

逐模块讲解随项目保存在 [docs/README.md](docs/README.md)，包含迁移对应关系、各模块原理和练习。文档不混入原课程或比赛仓库。

## 来源与使用说明

这是一份基于个人 PKU 课程学习项目进行结构迁移的新实现，不是对比赛编译器改名。当前版本在模块实现、测试和说明整理中使用了 AI 辅助。提交课程设计前应按老师要求说明来源与工具使用情况，成员需能解释并独立修改所承担的模块。仓库不预填个人贡献比例，也不代写个人课程报告。

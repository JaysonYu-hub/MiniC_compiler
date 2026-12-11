# 本地验证记录

日期：2026-12-09。此记录针对初始 MiniC 教学版本，不涉及 SysY 比赛平台或官方隐藏用例。

## 环境

- Windows 主机上的 WSL，发行版 Ubuntu-22.04-G。
- GNU C++ 11.4.0，C++17。
- Flex 2.6.4，Bison 3.8.2，Python 3.10.12。
- CMake Debug 构建，以及 UBSan/标准库断言构建。
- 未使用 Docker。

## 结果

| 检查 | 结果 |
| --- | --- |
| Flex/Bison 生成及 C++ 编译 | 通过；未屏蔽语法冲突检查 |
| minic_modules：模块接口、状态重置、手写 TAC/VM | 通过 |
| minic_regression：134 项黑盒检查 | 全部通过 |
| UBSan 与 _GLIBCXX_ASSERTIONS 下的两组 CTest | 2/2 通过，未报告未定义行为 |
| 三个示例的完整六阶段输出 | 已生成，结果符合预期 |
| 保存 .mvm 后独立执行 | 结果一致 |

普通构建最终 CTest 用时约 2.37 秒，UBSan 构建约 4.92 秒。这里是本机测试耗时，不是编译器性能评测指标。

## 三份演示结果

| 程序 | 结果 | VM 指令数 |
| --- | --- | --- |
| 01_arithmetic.mc | x=14，y=20，ok=true，return=0 | 40 |
| 02_branch.mc | 外层 x=7，内层 x=100，result=12，positive=true | 24 |
| 03_loop.mc | i=6，sum=15，safe=true，return=15 | 114 |

输出保存在 `out/arithmetic`、`out/branch`、`out/loop`。每个目录包含 Token、AST、符号表、TAC、目标文件和执行结果。out 为本地生成产物，已在 .gitignore 排除。

## 复现

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j4
ctest --test-dir build --output-on-failure
python3 tests/run_tests.py ./build/minic

cmake -S . -B build-ubsan -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=undefined -fno-sanitize-recover=all -D_GLIBCXX_ASSERTIONS" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=undefined"
cmake --build build-ubsan -j4
ctest --test-dir build-ubsan --output-on-failure
```

## 解释范围

测试证明这些本地样例和检查项在本次构建中通过，不证明符合尚未确认的所有 MiniC 语言细则。严格 bool 类型、初始化分析、整数边界、自定义 VM 等约定见 LANGUAGE.md。尚未完成的扩展不计入测试通过结论。

## 2026-12-11：AST 与文法重构

- 普通构建及 UBSan 构建的两组 CTest 均通过，黑盒回归共 138 项。
- 对 45 个正常程序分别比较七种模式的标准输出，共 315 次对比，重构前后完全一致。
- 新增具体 AST 节点与乘法优先级检查、嵌套 if/while 的 else 归属检查，以及错误解析后重新解析的生命周期测试。
- ASan/UBSan 构建开启泄漏检测后，两组 CTest 均通过，未报告内存错误或泄漏。

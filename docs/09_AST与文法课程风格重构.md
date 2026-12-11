# 09 AST 与文法课程风格重构

日期：2026-12-11。本次目标是降低从 PKU_course_compiler 迁移后的阅读成本，不新增语言功能，不修改后端指令集，不引入优化。

## 为什么调整

首版 MiniC 把所有表达式放在一个 Expr 结构中，用 Kind 决定哪些字段有效；语句也采用类似方式。与此同时，Bison 改成 C++ variant，并使用辅助构造函数。这些方案可以工作，但与原课程代码差距过大，学习时需要同时适应节点、语义值和调用接口三套变化。

这次恢复熟悉的“基类和具体子类”“%union 指针语义值”“明确 new 节点”写法。保留独立语义检查和 TAC，不把模块又合回 AST::Dump。

## 新旧对应

| 首版 MiniC | 当前形式 | 与原课程的联系 |
| --- | --- | --- |
| Expr::Kind::Literal | PrimaryExprAST | 对应整数常量节点，额外支持 bool |
| Expr::Kind::Name | LValAST | 保存名称，语义阶段绑定 symbol |
| Expr::Kind::Unary | UnaryExprAST | operand、op，不再借用 left |
| Expr::Kind::Binary | BinaryExprAST | left、right、op |
| Binding 与 Stmt::Decl | VarDefAST、VarDeclAST | 一个定义与一整条声明分开 |
| Stmt::Block | BlockAST | 顺序持有子语句 |
| Stmt::Assign | AssignAST | lval 与 exp 分开 |
| Stmt::If、Stmt::While | IfElseAST、WhileAST | 条件和语句体直接可见 |
| variant、ExprPtr | %union 中 ExprAST* 等字段 | 与课程中的 ast_val 思路相同 |
| additive、multiplicative | AddExp、MulExp | 恢复熟悉的文法名称 |
| if 优先级声明 | MatchedStmt/UnmatchedStmt | 恢复匹配/未匹配文法 |
| make_IDENT 与 MAP 宏 | 设置 yylval、显式 return IDENT 编号 | 不再隐藏适配层的具体分支 |

保留 ExprAST、StmtAST 两个中间基类，是为了让编译器在 C++ 层区分表达式和语句；不是每个字段都退回 BaseAST*。仍使用 Op 枚举，避免把拼错的字符串当成合法运算符。

## 如何读一个动作

以 `AddExp PLUS MulExp` 为例：

```cpp
auto left = std::unique_ptr<minic::ExprAST>($1);
auto right = std::unique_ptr<minic::ExprAST>($3);
$1 = nullptr;
$3 = nullptr;
$$ = new minic::BinaryExprAST(
    std::move(left), std::move(right), minic::Op::Plus, $2->pos);
```

1. `$1`、`$3` 是前面归约产生的两个表达式指针。
2. 局部 unique_ptr 接管它们。此后即使构造父节点时发生异常，局部变量也能释放子树。
3. 栈上的裸指针清空，避免异常清理时重复释放。
4. 父节点接管左右子树，`$$` 成为本次归约的结果。

正常归约不调用右侧符号的 %destructor；不能把“Bison 会清理错误栈”误解成“所有指针都不用管理”。成功路径靠动作移交所有权，失败路径靠 %destructor 与局部 unique_ptr 配合。

列表仍采用 vector<unique_ptr<StmtAST>> 或 vector<unique_ptr<VarDefAST>>，%union 只存列表指针。这样删除列表时能递归释放节点，不需要手写循环 delete 每个元素。

Token 的 Lexeme 指针则是借用，不是所有者。它指向 parse 期间不变的 Token 列表，因此没有对应的 delete。

## AST、语义、TAC 各负责什么

`ast.hpp/ast.cpp`：节点字段、构造函数和树形 Dump。这里没有类型检查算法，也没有 TAC 发射。

`semantic.cpp`：按具体节点 dynamic_cast 后，独立检查声明、类型和初始化。赋值左侧的 LValAST 只绑定符号，不当作读取，保证 `int x; x=1;` 仍然合法。

`tac.cpp`：按具体节点生成原有 TAC。短路的右侧仍放在专门基本块内；while 的条件仍在回边后重新计算。临时量和标签的分配顺序保持不变，便于逐字比较旧输出。

这里使用 dynamic_cast 是为了直观对照每种类的处理，没有声称提升编译性能。该教学项目不需要为了少量节点引入访问者或额外分发框架。

## if-else 的文法细节

MatchedStmt 表示不存在待匹配 else 的语句；UnmatchedStmt 表示仍存在这样的 if。else 因此结合最近的未匹配 if。

while 也必须分两种情况：`WHILE (...) MatchedStmt` 和 `WHILE (...) UnmatchedStmt`。否则会错误拒绝 `while (condition) if (other) statement;`，或者破坏穿过 while 的 else 结合。

## 哪些没有改

- Flex 规则、Token 列表和行列信息没有改。
- int/bool 的类型约定和确定初始化规则没有改。
- 目标 VM、后端槽布局和指令执行没有改。
- 数组、一般函数、优化等未实现功能没有借本次调整悄悄加入。
- Bison 保留 C++ Parser 外壳和 ParseContext，只把语义值改为 %union；不重新引入全局 root/yylval。
- 原 PKU_course_compiler 与比赛工程没有改。

## 如何验证

原回归继续运行；新增 AST 具体类与运算优先级检查、while 内未匹配 if/else 检查，并反复解析错误输入验证恢复。ASan/LSan 用于检查 %destructor 涉及的泄漏、重复释放与悬空访问，UBSan 检查未定义行为。

`tests/compare_frontends.py` 可对比两份二进制在七种模式下的输出。修改前的本地二进制保存在 `build/minic-before-ast-refactor`，该文件属于忽略的构建产物，不进入 Git。具体实测结果见 TEST_REPORT.md 中本次重构记录。

## 建议阅读顺序

先读 ast.hpp 的 BaseAST、BinaryExprAST、VarDefAST、BlockAST，再看 .y 中 VarDef、AddExp 和 MatchedStmt。确认能解释所有权交接后，最后读 semantic.cpp 和 tac.cpp 中同名节点的处理。

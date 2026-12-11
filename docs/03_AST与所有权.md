# 03 AST 与所有权：节点不再自己生成代码

对应源码：`src/ast/ast.hpp`、`ast.cpp`。

## 新 AST 如何组织

Program 拥有根 BlockAST。BaseAST 是公共基类，保存源码位置并声明虚函数 Dump；ExprAST 和 StmtAST 分别是表达式、语句的基类。每种具体节点有独立的类，不再通过 Kind 选择一组共享字段。

BinaryExprAST 只有 left、right 和 op；UnaryExprAST 使用 operand 和 op；PrimaryExprAST 保存字面量；LValAST 保存名称和符号编号。VarDeclAST 保存类型和多个 VarDefAST，VarDefAST 保存名称及可为空的 init_val。

AssignAST 拥有 lval 和 exp；IfElseAST 拥有 condition、then_stmt、else_stmt；WhileAST 拥有 condition 和 body。读类声明就能知道节点的结构，不必再记住“Unary 的操作数存在 left”之类约定。

## unique_ptr 为什么要 move

表达式 `1+2` 的两个子树在语法归约后交给新的 BinaryExprAST。动作先将裸指针放进局部 unique_ptr，再清空 Bison 栈中的原指针，最后用 std::move 转交给父节点。std::move 不复制子树，新父节点负责最终释放。

子节点列表采用 vector<unique_ptr<StmtAST>>。vector 管理顺序，unique_ptr 管理节点生命周期；不是“vector 和 unique_ptr 二选一”。%union 保存指向列表的裸指针，%destructor 在语法失败时删除列表；列表内部的 unique_ptr 随之释放子树。不能把 unique_ptr 对象本身直接当作普通 %union 字段。

## AST 上为什么保存类型和 Symbol ID

这些字段是语义分析结果：

- `type` 记录表达式是 int 还是 bool。
- `symbol` 记录名称实际引用哪个声明。
- `pos` 用于各阶段把问题定位回源码。

语义分析修改的是注解，不改变树的父子结构。TAC 生成器拿到的是已经检查并绑定的 AST，不再次根据名字寻找变量。

## Dump 与 Eval 的区别

旧 Dump 输出的是 Koopa IR。现在 printAST 调用节点的虚函数 Dump，只显示语法结构。独立 SemanticAnalyzer 使用 dynamic_cast 识别节点并做语义检查，独立 TACGenerator 负责生成代码。这里选择直观的类型分支，不额外引入访问者框架；这不是面向比赛编译速度的优化。

旧 BaseAST::Eval 默认返回 0。新版本没有通用 Eval，避免把“不支持求值”误当作常量零。以后做常量折叠，应返回明确的可求值结果或失败状态，并保留除零、溢出的语义。

## 阅读练习

运行示例的 `--ast`。找到 If 的 condition、Body 和 Else；再找到 Decl 下的 Binding 和初始化表达式。解释为什么初值可以为空，但 Binary 的两个操作数不能为空。

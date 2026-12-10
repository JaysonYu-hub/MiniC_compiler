# 03 AST 与所有权：节点不再自己生成代码

对应源码：`src/ast/ast.hpp`、`ast.cpp`。

## 新 AST 如何组织

Program 拥有根 Block。Stmt 区分 Block、Decl、Assign、If、While、Empty、Return；Expr 区分 Literal、Name、Unary、Binary。它们使用 Kind 枚举和 switch 访问，不引入访问者框架。

这一版沿用原项目用 unique_ptr 表达子节点所有权的方式，但不照搬每种节点一个子类的完整结构。对当前小语法，少量节点标签足以清楚表示结构。代价是一个结构里有些字段只对特定 Kind 有效，访问时必须先判断 Kind。

例如 Binary 必须有 left/right；Unary 只使用 left；Literal 使用 value/type；Name 使用 name，语义检查后再填 symbol。

## unique_ptr 为什么要 move

表达式 `1+2` 的两个子树在语法归约后交给新的 Binary 节点。std::move 不复制子树，而是转交独占所有权。归约结束后，旧语义值不再持有节点，新父节点负责最终释放。

子节点列表采用 vector<unique_ptr<Stmt>>。vector 管理顺序，unique_ptr 管理节点生命周期；不是“vector 和 unique_ptr 二选一”。Bison C++ variant 可以直接保存这些类型，不再用 vector<BaseAST*> 手动接管每个元素。

## AST 上为什么保存类型和 Symbol ID

这些字段是语义分析结果：

- `type` 记录表达式是 int 还是 bool。
- `symbol` 记录名称实际引用哪个声明。
- `pos` 用于各阶段把问题定位回源码。

语义分析修改的是注解，不改变树的父子结构。TAC 生成器拿到的是已经检查并绑定的 AST，不再次根据名字寻找变量。

## Dump 与 Eval 的区别

旧 Dump 输出的是 Koopa IR。新 printAST 只显示语法结构，TACGenerator 才负责生成代码。

旧 BaseAST::Eval 默认返回 0。新版本没有通用 Eval，避免把“不支持求值”误当作常量零。以后做常量折叠，应返回明确的可求值结果或失败状态，并保留除零、溢出的语义。

## 阅读练习

运行示例的 `--ast`。找到 If 的 condition、Body 和 Else；再找到 Decl 下的 Binding 和初始化表达式。解释为什么初值可以为空，但 Binary 的两个操作数不能为空。

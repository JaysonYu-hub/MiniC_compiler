# 05 TAC 与控制流：把树展开为执行顺序

对应源码：`src/ir/tac.hpp`、`tac.cpp`。

## 不是拼字符串

TACProgram 保存 Instruction 列表。Operand 明确区分 Constant、Variable、Temporary，标签使用整数编号。打印时才格式化成 v0、t0、L0。

这样后端不需要判断某个字符串开头是不是 `%`，也不需要解析 `x = y + z`。变量 v 的编号来自语义符号表，临时量 t 的编号由当前生成器分配，两者命名空间分开。

## 表达式生成

以 `int x=2+3*4;` 为例，先递归生成乘法，再生成加法，最后把结果赋给 x：

```text
t1 = 3 * 4
t0 = 2 + t1
v0 = t0
```

当前实现会先为外层预留临时量，所以 t1 可能先于 t0 定义。编号不表示执行顺序，指令列表的顺序才表示执行顺序。它不是 SSA 优化器，不要求编号递增定义。

## if-else

生成条件值后，用 Cjmp 分到 then/else。then 完成后跳到 end；else 完成后顺序落入 end。每次创建新标签，整个生成任务内不重复。

嵌套 if 只是在某个分支里递归插入另一组控制流，不需要使用源码变量名拼标签。

## while

```text
Label head
计算条件
Cjmp (condition, body, end)
Label body
循环体
Jmp head
Label end
```

关键是条件的计算指令放在 head 后面，因此每一轮都会重新计算。若放到循环之前，条件变量在循环体内更新也不会影响跳转。

## 逻辑短路

对于 `a && b`，先把结果临时量设为 false。a 为真才进入 rhs 块计算 b，再把 b 的值写入结果；a 为假直接跳到 end。

对于 `a || b`，先把结果设为 true，a 为假才进入 rhs。

不能先递归生成两侧全部代码，再生成普通 AND/OR 指令。这样 `true || (1/0>0)` 仍会执行除零，与短路语义不符。

结果临时量可能在不同路径被赋值。这是普通 TAC 的合法行为，不是 SSA。以后如果实现 SSA，需要单独的变量重命名和汇合表示，不能声称当前已经是 SSA。

## 与原课程的对应

原 BinaryExprAST::Dump 为短路结果 alloc 一个临时存储，再沿不同路径 store。这里保留分支结构，但用可赋值的 TAC 临时量替代 Koopa alloc/load/store。

## 练习

对 `false || (true && false)` 手写块图，对照 `--tac`。再把右侧替换成除零比较，判断哪些路径应触发运行时错误。

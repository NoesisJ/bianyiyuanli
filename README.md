# SNL 编译原理课程设计项目

本项目是一个完整的 SNL（Small Nested Language）编译器课程设计实现。项目固定使用 C++17，运行形态为 Windows 命令行工具，输入 `.snl` 源程序，输出词法、语法、语义、中间代码、优化代码和 32 位 MIPS 汇编等完整编译产物。生成的汇编面向 MARS，可使用仓库中的 `Mars for Compile 2022.jar` 直接运行验证。

项目实现集中在 `src/main.cpp`，不是最小 demo。它包含 Lexer、递归下降语法分析器、LL(1) 分析器、语义分析器、四元式生成器、优化器、MIPS 后端和命令行流水线。测试目录覆盖正确程序、词法错误、语法错误、语义错误和 MARS 运行样例。

## 快速验证

在项目根目录执行：

```bat
build.bat
scripts\validate_all.bat
```

严格验证脚本会完成以下检查：

- 编译所有合法样例并生成全部输出文件。
- 使用 MARS 运行生成的 `.asm`，检查输出是否等于期望值。
- 检查词法、语法、语义错误样例是否能正确报错。
- 检查错误输入不会继续生成真实后端代码。

当前验证通过的核心运行结果：

| 样例 | 覆盖能力 | MARS 期望输出 |
|---|---|---|
| `tests\valid\basic.snl` | 表达式优先级、赋值、输出 | `11` |
| `tests\valid\char_extension.snl` | `CHARC` 兼容扩展 | `65` |
| `tests\valid\array_lower_bound.snl` | 非 1 下界数组访问 | `6` |
| `tests\valid\scope_shadow.snl` | 嵌套作用域遮蔽 | `2`、`1` |
| `tests\valid\structures.snl` | 数组、记录、while、if | `12` |
| `tests\valid\procedure_recursive.snl` | 过程调用、递归 | `120` |
| `tests\valid\var_nested.snl` | 嵌套过程、`VAR` 参数写回 | `7` |
| `tests\valid\io.snl` | `read`、`write` | 输入 `5`，输出 `6` |

## 环境要求

- Windows 命令行环境。
- C++17 编译器，推荐 MinGW `g++` 或 Visual Studio C++。
- 可选：CMake 3.12 及以上。
- Java 运行环境，用于运行 `Mars for Compile 2022.jar`。

`build.bat` 会优先使用 CMake；如果找不到 CMake，则回退到：

```bat
g++ -std=c++17 -O2 src\main.cpp -o snlc.exe
```

## 命令行入口

统一入口为 `snlc.exe`：

```bat
snlc.exe lex input.snl
snlc.exe parse-rd input.snl
snlc.exe parse-ll1 input.snl
snlc.exe sema input.snl
snlc.exe ir input.snl
snlc.exe opt input.snl
snlc.exe mips input.snl
snlc.exe all input.snl
```

所有命令都会向屏幕输出阶段结果，并把对应文件写入 `output\`。常用命令是：

- `all`：完整运行词法、递归下降、LL(1)、语义、IR、优化、MIPS。
- `parse-ll1`：导出 FIRST、FOLLOW、PREDICT、LL(1) 表和栈式分析过程。
- `mips`：生成 `output\<输入文件名>.asm`。

## 输出产物

以 `tests\valid\basic.snl` 为例，`snlc.exe all tests\valid\basic.snl` 会生成：

| 文件 | 作用 |
|---|---|
| `output\basic.tokens.txt` | Token 序列，包含行列、词法类别、语义值 |
| `output\basic.lex.errors.txt` | 词法错误列表 |
| `output\basic.rd.ast.txt` | 递归下降 AST 层次文本 |
| `output\basic.rd.ast.dot` | 递归下降 AST 的 DOT 图 |
| `output\basic.rd.ast.svg` | 递归下降 AST 的 SVG 图 |
| `output\basic.parse-rd.errors.txt` | 递归下降语法错误 |
| `output\basic.ll1.grammar.md` | FIRST/FOLLOW/PREDICT/LL(1) 表 |
| `output\basic.ll1.trace.txt` | LL(1) 分析栈轨迹 |
| `output\basic.ll1.ast.txt/.dot/.svg` | LL(1) 构造的语法树 |
| `output\basic.symbols.csv` | 嵌套作用域符号表 |
| `output\basic.sema.errors.txt` | 语义错误 |
| `output\basic.ir.txt` | 原始四元式 |
| `output\basic.opt.ir.txt` | 优化后四元式 |
| `output\basic.asm` | MARS 可运行的 32 位 MIPS 汇编 |

## 已实现模块

### 词法分析

`Lexer` 采用 DFA 风格扫描。支持大小写字母、数字、空白、保留字、标识符、无符号整数、单字符界符、双字符界符 `:=`、数组下标界限符 `..`、注释 `{...}` 和字符常量兼容扩展 `CHARC`。错误处理覆盖非法字符、数字开头非法 token、未闭合注释、孤立 `}`、非法字符常量，并带文件名、行号、列号、出错片段和中文说明。

### 语法分析

项目同时实现两套语法分析：

- `ParserRD`：按 SNL 文法写成递归下降函数，生成工程 AST。
- `GrammarInfo + LL1Parser`：登记规范产生式，自动计算 FIRST、FOLLOW、PREDICT 和 LL(1) 分析表，执行标准栈式分析，并构造独立 LL(1) 树。

两套分析都会导出层次文本 AST、DOT 和 SVG。SVG 不依赖外部 Graphviz，便于答辩材料直接引用。

### 语义分析

`SemanticAnalyzer` 构建嵌套作用域树和符号表。支持全局作用域、过程作用域、类型符号、变量符号、过程符号、形参符号和记录域信息。检查重复定义、未声明、类别错误、数组下标类型和越界、记录域访问、赋值类型、过程实参与形参数量和类型、`VAR` 参数必须传变量、条件表达式必须是内部 bool、算术表达式必须为 integer。

### 中间代码和优化

`IRGenerator` 从 AST 生成四元式 `(op, arg1, arg2, result)`。变量名在 IR 阶段解析成作用域限定名，例如 `global.x`、`global.outer.acc`，避免局部变量遮蔽和嵌套过程冲突。数组访问会按声明下界修正为 0 基偏移。

`Optimizer` 实现常量折叠、常量传播、代数化简、公共子表达式消除、保守循环不变式外提、不可达代码删除和死临时量删除。优化策略以正确性为优先，不跨复杂控制流做激进推断。

### MIPS 后端

`MipsGenerator` 生成 MARS 兼容的 32 位 MIPS 汇编。后端使用静态数据槽保存变量和临时量，表达式计算使用 `$t0/$t1/$t2` 等寄存器。过程调用通过 `jal` / `jr $ra`，调用前保存返回地址，并保存/恢复被调过程的形参槽和局部槽以支持递归。`VAR` 形参在过程返回后写回实参。数组元素通过基址加 `index * 4` 访问，记录域通过字段限定标签映射。

## 文法与兼容扩展

实现基于 `项目要求.md` 中的 106 条校正规范文法。代码中的 `GrammarInfo::build()` 逐条登记产生式，并据此计算 FIRST、FOLLOW、PREDICT 和 LL(1) 表。

`CHARC` 是兼容扩展：需求文档明确给出字符起始/结束符 `'`，但主文法未强制字符常量产生式。因此项目在 Lexer 中识别单字符常量，并在扩展文法中加入 `Factor ::= CHARC`。该扩展不改变原有合法 SNL 程序集合，只让 `char` 类型样例可被完整编译验证。

## MARS 使用

打开 GUI：

```bat
java -jar "Mars for Compile 2022.jar"
```

命令行运行生成的汇编：

```bat
snlc.exe mips tests\valid\structures.snl
java -jar "Mars for Compile 2022.jar" nc output\structures.asm
```

GUI 方式：

1. 运行 `java -jar "Mars for Compile 2022.jar"`。
2. `File -> Open` 打开 `output\<name>.asm`。
3. 点击 Assemble。
4. 点击 Run。
5. 在 Run I/O 窗口查看输出。

## 答辩建议阅读顺序

1. `docs\01_analysis.md`：说明需求、架构、文法、语义规则和运行时方案。
2. `docs\design.md`：按代码模块讲清楚每个类和关键算法。
3. `docs\coverage.md`：对照项目要求说明实现位置和测试证据。
4. `docs\testing.md`：说明每个样例覆盖什么，如何证明项目可运行。
5. `docs\file_inventory.md`：回答每个文件是什么、有什么用。

## 重要边界

- `output\*.ll1.grammar.md` 是程序运行生成的文法报告，不是手工维护文档。
- `项目要求.md` 是原始需求文件，作为实现和答辩对照依据，不建议改写。
- 后端运行时是教学型实现：使用静态槽位加调用保存/恢复模拟活动记录，保证当前 SNL 样例的递归、嵌套过程和 `VAR` 参数语义正确。

# 项目文件清单

本文回答“整个项目里每个文件是什么、干什么”。项目文件分为三类：

- 手工维护文件：源码、脚本、文档、测试样例和需求资料。
- 构建产物：`snlc.exe`。
- 编译运行生成产物：`output\` 下文件，可由命令重新生成。

## 1. 根目录文件

| 文件 | 类型 | 作用 |
|---|---|---|
| `README.md` | 手工维护文档 | 项目总览、快速验证、模块摘要、MARS 使用和答辩阅读顺序 |
| `项目要求.md` | 原始需求文档 | 用户给出的课程设计完整要求，是实现和验收对照依据，不建议改写 |
| `src\main.cpp` | C++ 源码 | 编译器完整实现，包含 Lexer、ParserRD、LL(1)、语义分析、IR、优化、MIPS 和命令行入口 |
| `CMakeLists.txt` | 构建配置 | CMake 项目定义，设置 C++17，生成 `snlc` 可执行程序 |
| `build.bat` | 构建脚本 | Windows 一键构建；优先 CMake，失败或缺失时可用 g++ 路径 |
| `run_tests.bat` | 测试脚本 | 批量运行合法样例、词法错误、语法错误和语义错误，生成 `output\` 文件 |
| `snlc.exe` | 构建产物 | 当前已编译出的命令行编译器 |
| `Mars for Compile 2022.jar` | 第三方工具 | MARS 模拟器，用于运行生成的 32 位 MIPS 汇编 |
| `InstructionStatistics.txt` | MARS 产物 | MARS 运行后可能生成的指令统计文件，不属于编译器源码 |
| `编译原理课程设计.pdf` | 课程资料 | 课程设计说明材料 |
| `编译程序的设计与实现(书稿电子版)JPG.pdf` | 课程资料 | 编译原理相关书稿资料 |

## 2. docs 文档目录

| 文件 | 作用 |
|---|---|
| `docs\01_analysis.md` | 前置分析：需求理解、总体架构、文法、Token、AST、LL(1)、符号表、IR、MIPS 运行时和测试规划 |
| `docs\design.md` | 详细设计：按 `src\main.cpp` 模块解释类、数据结构、算法和关键边界 |
| `docs\build.md` | 构建说明：环境要求、CMake/g++ 构建、验证、常见问题 |
| `docs\usage.md` | 使用说明：所有命令、输出文件后缀、MARS 运行和答辩演示流程 |
| `docs\testing.md` | 测试说明：每个测试样例覆盖点、验证脚本逻辑、如何新增测试 |
| `docs\coverage.md` | 覆盖矩阵：项目要求到实现位置、输出文件和测试证据的映射 |
| `docs\file_inventory.md` | 本文件：项目所有文件和生成产物说明 |

## 3. scripts 脚本目录

| 文件 | 作用 |
|---|---|
| `scripts\run_mars_basic.bat` | 先对 `tests\valid\basic.snl` 生成 MIPS，再用 MARS 命令行运行 |
| `scripts\validate_all.bat` | 严格验证脚本：合法样例、MARS 输出、错误样例、后端阻断全部检查 |

## 4. tests\valid 合法样例

| 文件 | 作用 |
|---|---|
| `tests\valid\basic.snl` | 基础程序，覆盖变量声明、表达式优先级、赋值和 `write` |
| `tests\valid\char_extension.snl` | 字符常量兼容扩展样例，验证 `CHARC` 和 `char` 变量 |
| `tests\valid\array_lower_bound.snl` | 非 1 下界数组样例，验证数组下界修正 |
| `tests\valid\scope_shadow.snl` | 作用域遮蔽样例，验证局部变量与全局变量同名时的限定名处理 |
| `tests\valid\structures.snl` | 结构样例，覆盖类型声明、数组、记录、while、if、记录域访问 |
| `tests\valid\procedure_recursive.snl` | 递归过程样例，验证过程调用和递归保存/恢复 |
| `tests\valid\var_nested.snl` | 嵌套过程和 `VAR` 参数样例，验证外层变量访问和引用写回 |
| `tests\valid\io.snl` | 输入输出样例，验证 MARS syscall 读整数和写整数 |

## 5. tests\lex_errors 词法错误样例

| 文件 | 作用 |
|---|---|
| `tests\lex_errors\illegal_char.snl` | 包含非法字符 `@`，验证非法字符报错 |
| `tests\lex_errors\illegal_char_constant.snl` | 包含 `'ab'`，验证非法字符常量报错 |
| `tests\lex_errors\illegal_token.snl` | 包含 `12abc`，验证数字开头非法 token 报错 |
| `tests\lex_errors\unclosed_comment.snl` | 包含未闭合 `{` 注释，验证注释错误 |
| `tests\lex_errors\unmatched_comment_end.snl` | 包含孤立 `}`，验证注释结束符不匹配 |

## 6. tests\syntax_errors 语法错误样例

| 文件 | 作用 |
|---|---|
| `tests\syntax_errors\missing_end.snl` | 缺少程序体 `end` |
| `tests\syntax_errors\missing_endwh.snl` | 缺少 while 的 `endwh` |
| `tests\syntax_errors\missing_fi.snl` | 缺少 if 的 `fi` |
| `tests\syntax_errors\missing_rparen.snl` | 缺少右括号 |
| `tests\syntax_errors\missing_semicolon.snl` | 两条语句之间缺少分号 |
| `tests\syntax_errors\trailing_semicolon.snl` | 最后一条语句后多余分号 |
| `tests\syntax_errors\wrong_order.snl` | 声明和程序体顺序错误 |

## 7. tests\semantic_errors 语义错误样例

| 文件 | 作用 |
|---|---|
| `tests\semantic_errors\array_record_errors.snl` | 验证数组越界、非数组下标、非法记录域、非记录字段访问 |
| `tests\semantic_errors\duplicate_definition.snl` | 验证同一作用域重复定义 |
| `tests\semantic_errors\duplicate_param_local.snl` | 验证形参与局部变量重名 |
| `tests\semantic_errors\expression_type_errors.snl` | 验证表达式和赋值类型错误 |
| `tests\semantic_errors\forward_type_errors.snl` | 验证类型别名前向引用错误 |
| `tests\semantic_errors\procedure_call_errors.snl` | 验证过程实参数量、类型、`VAR` 参数和非过程调用错误 |
| `tests\semantic_errors\record_nested_errors.snl` | 验证记录嵌套限制 |
| `tests\semantic_errors\type_constraint_errors.snl` | 验证数组基类型只能是 `integer` 或 `char` |
| `tests\semantic_errors\undeclared_and_category.snl` | 验证未声明标识符和类别错误 |

## 8. output 生成目录

`output\` 下文件不是手工维护文件，全部由 `snlc.exe` 生成。当前目录中有以下输入前缀：

```text
array_lower_bound
array_record_errors
basic
char_extension
duplicate_definition
duplicate_param_local
expression_type_errors
forward_type_errors
illegal_char
illegal_char_constant
illegal_token
io
missing_end
missing_endwh
missing_fi
missing_rparen
missing_semicolon
procedure_call_errors
procedure_recursive
record_nested_errors
scope_shadow
structures
trailing_semicolon
type_constraint_errors
unclosed_comment
undeclared_and_category
unmatched_comment_end
var_nested
wrong_order
```

每个前缀根据运行命令可能生成下列后缀。理解后缀即可理解 `output\` 中每个具体文件的作用。例如 `output\basic.ir.txt` 表示 `basic.snl` 的原始四元式。

| 后缀 | 作用 |
|---|---|
| `.tokens.txt` | Token 序列 |
| `.lex.errors.txt` | 词法错误 |
| `.rd.ast.txt` | 递归下降 AST 文本 |
| `.rd.ast.dot` | 递归下降 AST DOT 图 |
| `.rd.ast.svg` | 递归下降 AST SVG 图 |
| `.parse-rd.errors.txt` | 递归下降语法错误 |
| `.ll1.grammar.md` | LL(1) 文法报告，包含 FIRST/FOLLOW/PREDICT/分析表 |
| `.ll1.trace.txt` | LL(1) 分析栈轨迹 |
| `.ll1.ast.txt` | LL(1) AST 文本 |
| `.ll1.ast.dot` | LL(1) AST DOT 图 |
| `.ll1.ast.svg` | LL(1) AST SVG 图 |
| `.ll1.ast-consistency.txt` | LL(1) 与递归下降 AST 的对照信息 |
| `.symbols.csv` | 语义分析符号表 |
| `.sema.errors.txt` | 语义错误 |
| `.ir.txt` | 原始四元式 IR；错误输入中为“后端跳过”占位说明 |
| `.opt.ir.txt` | 优化后四元式 IR；错误输入中为“后端跳过”占位说明 |
| `.asm` | MIPS 汇编；错误输入中为“backend skipped”占位说明 |

## 9. 输出文件举例

以 `basic.snl` 为例：

| 文件 | 作用 |
|---|---|
| `output\basic.tokens.txt` | `basic.snl` 的 Token 序列 |
| `output\basic.lex.errors.txt` | `basic.snl` 的词法错误 |
| `output\basic.rd.ast.txt` | 递归下降 AST 文本 |
| `output\basic.rd.ast.dot` | 递归下降 AST DOT |
| `output\basic.rd.ast.svg` | 递归下降 AST SVG |
| `output\basic.parse-rd.errors.txt` | 递归下降语法错误 |
| `output\basic.ll1.grammar.md` | LL(1) 文法集合和分析表 |
| `output\basic.ll1.trace.txt` | LL(1) 分析过程 |
| `output\basic.ll1.ast.txt` | LL(1) AST 文本 |
| `output\basic.ll1.ast.dot` | LL(1) AST DOT |
| `output\basic.ll1.ast.svg` | LL(1) AST SVG |
| `output\basic.ll1.ast-consistency.txt` | LL(1) 和 RD 对照信息 |
| `output\basic.symbols.csv` | 符号表 |
| `output\basic.sema.errors.txt` | 语义错误 |
| `output\basic.ir.txt` | 原始四元式 |
| `output\basic.opt.ir.txt` | 优化四元式 |
| `output\basic.asm` | MARS 可运行汇编 |

其他 `output\<prefix>.*` 文件按同样规则解释。

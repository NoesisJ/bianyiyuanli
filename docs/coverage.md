# 项目要求覆盖矩阵

本文按 `项目要求.md` 对当前实现进行覆盖说明。用途是答辩时快速回答“要求中的某项在哪里实现、如何证明”。

## 1. 总体交付覆盖

| 要求 | 实现位置 | 证明材料 |
|---|---|---|
| C++ 实现 | `src\main.cpp` | `build.bat`、`CMakeLists.txt` |
| Windows 本地运行 | `build.bat`、`.bat` 脚本 | 可在 cmd/PowerShell 执行 |
| 命令行工具 | `main()`、`command*()` | `snlc.exe <command> <input>` |
| README | `README.md` | 根目录文档 |
| 设计说明 | `docs\design.md` | 模块级设计 |
| 构建说明 | `docs\build.md` | 构建步骤 |
| 使用说明 | `docs\usage.md` | 命令和 MARS 使用 |
| 测试说明 | `docs\testing.md` | 样例和验证脚本 |
| 示例输入 | `tests\**\*.snl` | 正确/错误样例 |
| 示例输出 | `output\*` | 运行命令生成 |

## 2. SNL 语言结构覆盖

| 语言要求 | 实现位置 | 测试/输出 |
|---|---|---|
| 程序头 `program ID` | `ParserRD::parseProgramHead` | 所有合法样例 |
| 类型声明 | `parseTypeDecPart`、`SemanticAnalyzer::analyzeTypeK` | `structures.snl` |
| 变量声明 | `parseVarDecPart`、`analyzeVarK` | 所有合法样例 |
| 过程声明 | `parseProcDec`、`analyzeProcK`、`analyzeProc` | `procedure_recursive.snl` |
| 嵌套过程 | `parseProcDeclPart`、作用域树 | `var_nested.snl` |
| 递归调用 | `IRGenerator::lookupProc`、`MipsGenerator` 调用保存 | `procedure_recursive.snl` |
| `begin ... end` 程序体 | `parseProgramBody` | 所有合法样例 |
| 最后一条语句不加分号 | `parseStmList` | `trailing_semicolon.snl` |
| 程序最后 `.` | `parseProgram` | `missing_end.snl` 等错误样例 |

## 3. 词法分析覆盖

| 要求 | 实现位置 | 测试/输出 |
|---|---|---|
| 标识符 | `Lexer::scan` 字母分支 | `output\basic.tokens.txt` |
| 保留字 | `keywordMap()` | 所有样例 |
| 无符号整数 `INTC` | `Lexer::scan` 数字分支 | `basic.snl` |
| 单字符分界符 | `Lexer::scan` switch 分支 | 所有样例 |
| 双字符 `:=` | `Lexer::scan` 冒号分支 | 所有赋值样例 |
| 数组界限符 `..` | `Lexer::scan` 点号分支 | `array_lower_bound.snl` |
| 注释 `{...}` | `Lexer::skipComment` | `unclosed_comment.snl` |
| 字符起止符 `'` | `Lexer::scanCharConstant` | `char_extension.snl` |
| 非法字符 | `Lexer::addError` | `illegal_char.snl` |
| 未闭合注释 | `skipComment` | `unclosed_comment.snl` |
| 非法 token | 数字后接字母检查 | `illegal_token.snl` |
| 非法字符常量 | `scanCharConstant` | `illegal_char_constant.snl` |
| 错误含文件/行/列/片段/中文说明 | `CompileError::toString` | `output\*.errors.txt` |

## 4. 递归下降语法分析覆盖

| 要求 | 实现位置 | 证明材料 |
|---|---|---|
| 每类非终结符递归函数 | `ParserRD` 各 `parse*` 函数 | `docs\design.md` 函数表 |
| `match/expect` 风格 | `ParserRD::match`、`expect` | 源码 |
| lookahead 分支 | `typeStart`、`stmStart`、`parseIdStartedStm` | 源码 |
| 错误恢复 | `parseStmList` 停止符集合 | 语法错误样例 |
| AST 文本输出 | `astText` | `output\*.rd.ast.txt` |
| AST DOT 输出 | `astDot` | `output\*.rd.ast.dot` |
| AST SVG 输出 | `astSvg` | `output\*.rd.ast.svg` |

## 5. LL(1) 分析覆盖

| 要求 | 实现位置 | 输出 |
|---|---|---|
| 产生式登记 | `GrammarInfo::build` | `output\*.ll1.grammar.md` |
| FIRST 计算 | `GrammarInfo::computeFirst` | `output\*.ll1.grammar.md` |
| FOLLOW 计算 | `GrammarInfo::computeFollow` | `output\*.ll1.grammar.md` |
| PREDICT 计算 | `computePredictAndTable` | `output\*.ll1.grammar.md` |
| LL(1) 表构造 | `computePredictAndTable` | `output\*.ll1.grammar.md` |
| 冲突检查 | `GrammarInfo::conflicts` | `output\*.ll1.grammar.md` |
| 标准栈式分析 | `LL1Parser::parse` | `output\*.ll1.trace.txt` |
| LL(1) 树构造 | `LL1Parser::parse` 节点栈 | `output\*.ll1.ast.*` |
| 与 RD 对照 | `commandParseLL1` | `output\*.ll1.ast-consistency.txt` |

## 6. 语义分析覆盖

| 语义要求 | 实现位置 | 测试 |
|---|---|---|
| 嵌套作用域 | `Scope`、`lookup` | `scope_shadow.snl`、`var_nested.snl` |
| 显式声明 | `lookup` + `analyzeVariable` | `undeclared_and_category.snl` |
| 同层重名检查 | `define` | `duplicate_definition.snl` |
| 类型名/变量名/过程名类别 | `SymbolKind` 检查 | `undeclared_and_category.snl`、`procedure_call_errors.snl` |
| 过程形参表 | `ParamInfo`、`extractParams` | `procedure_call_errors.snl` |
| `VAR` 参数 | `isRefParam`、`analyzeCall` | `var_nested.snl`、`procedure_call_errors.snl` |
| 数组基类型限制 | `resolveType` | `type_constraint_errors.snl` |
| 数组上下界 | `resolveType`、`analyzeVariable` | `array_record_errors.snl` |
| 记录域检查 | `resolveType`、`analyzeVariable` | `array_record_errors.snl` |
| 禁止记录嵌套 | `resolveType` | `record_nested_errors.snl` |
| 赋值类型检查 | `analyzeStmt` | `expression_type_errors.snl` |
| 算术表达式类型 | `analyzeExp` | `expression_type_errors.snl` |
| 关系表达式内部 bool | `analyzeExp`、`analyzeStmt` | `expression_type_errors.snl` |
| 过程参数数量 | `analyzeCall` | `procedure_call_errors.snl` |
| 过程参数类型 | `analyzeCall` | `procedure_call_errors.snl` |
| 符号表导出 | `symbolCsv`、`dumpScopeCsv` | `output\*.symbols.csv` |

## 7. IR 和优化覆盖

| 要求 | 实现位置 | 输出/样例 |
|---|---|---|
| 四元式结构 | `struct Quad` | `output\*.ir.txt` |
| 赋值 IR | `IRGenerator::genStmt` | `basic.snl` |
| 算术/关系 IR | `IRGenerator::genExp` | `basic.snl`、`structures.snl` |
| if/while IR | `genStmt` 标签和跳转 | `structures.snl` |
| read/write IR | `genStmt` | `io.snl` |
| call/param/return IR | `genStmt`、`genProcedure` | `procedure_recursive.snl` |
| 作用域限定名 | `IRGenerator::Env`、`lookupVar` | `scope_shadow.snl` |
| 数组下界修正 | `adjustedIndex` | `array_lower_bound.snl` |
| 记录域映射 | `genVar` | `structures.snl` |
| 常量折叠 | `constantPropagationAndFold` | `output\*.opt.ir.txt` |
| 常量传播 | `constantPropagationAndFold` | `output\*.opt.ir.txt` |
| 代数化简 | `constantPropagationAndFold` | `output\*.opt.ir.txt` |
| 公共子表达式 | `commonSubexpr` | `output\*.opt.ir.txt` |
| 循环不变式外提 | `loopInvariantHoist` | `output\*.opt.ir.txt` |
| 不可达代码删除 | `unreachableElimination` | `output\*.opt.ir.txt` |
| 死临时量删除 | `deadTempElimination` | `output\*.opt.ir.txt` |

## 8. MIPS 后端覆盖

| 要求 | 实现位置 | 测试/输出 |
|---|---|---|
| 32 位 MIPS 汇编 | `MipsGenerator::generate` | `output\*.asm` |
| MARS 可运行 | `scripts\validate_all.bat` | MARS 输出检查 |
| `.data` / `.text` | `generate` | `output\*.asm` |
| 整数常量 | `load` 立即数分支 | `basic.snl` |
| 变量装载/存储 | `load`、`store` | 所有样例 |
| 算术运算 | `emitOp` | `basic.snl` |
| 比较和条件跳转 | `emitOp`、`jz` | `structures.snl` |
| if/while | `label`、`jmp`、`jz` | `structures.snl` |
| read/write | syscall 5/1/4 | `io.snl` |
| 过程调用 | `param`、`call`、`jal` | `procedure_recursive.snl` |
| return | `return`、`jr $ra` | 过程样例 |
| 嵌套过程静态作用域 | IR 限定名 + 后端标签 | `var_nested.snl` |
| 递归 | 调用保存/恢复槽位 | `procedure_recursive.snl` |
| `VAR` 写回 | `procParamRefs` 写回逻辑 | `var_nested.snl` |
| 数组访问 | `load/store` 数组分支 | `array_lower_bound.snl` |
| 记录域访问 | `labelOf(baseVar)` | `structures.snl` |
| 栈向低地址增长 | `addiu $sp, $sp, -4` | `output\*.asm` |
| 返回地址保存 | `$ra` 入栈/出栈 | 过程样例 |

## 9. 可视化和导出覆盖

| 要求 | 实现位置 | 输出 |
|---|---|---|
| AST 文本 | `astText` | `*.ast.txt` |
| AST 图形 | `astDot`、`astSvg` | `*.ast.dot`、`*.ast.svg` |
| 符号表 CSV | `SemanticAnalyzer::symbolCsv` | `*.symbols.csv` |
| LL(1) 表 Markdown | `GrammarInfo::markdown` | `*.ll1.grammar.md` |
| IR 文本 | `quadsText` | `*.ir.txt` |
| 优化 IR 文本 | `quadsText` | `*.opt.ir.txt` |
| 错误报告文本 | `errorsText` | `*.errors.txt` |

## 10. 测试覆盖

| 测试要求 | 文件 |
|---|---|
| 基本类型、变量、表达式 | `tests\valid\basic.snl` |
| 类型声明、数组、记录 | `tests\valid\structures.snl` |
| 非 1 下界数组 | `tests\valid\array_lower_bound.snl` |
| 过程声明、递归调用 | `tests\valid\procedure_recursive.snl` |
| 嵌套过程、`VAR` 参数 | `tests\valid\var_nested.snl` |
| 作用域遮蔽 | `tests\valid\scope_shadow.snl` |
| read/write | `tests\valid\io.snl` |
| 字符常量扩展 | `tests\valid\char_extension.snl` |
| 词法错误 | `tests\lex_errors\*.snl` |
| 语法错误 | `tests\syntax_errors\*.snl` |
| 语义错误 | `tests\semantic_errors\*.snl` |
| MARS 运行 | `scripts\validate_all.bat` |
| 错误输入阻断后端 | `scripts\validate_all.bat` |

## 11. 明确说明的扩展和边界

| 项目 | 说明 |
|---|---|
| `CHARC` | 兼容扩展，用于支持 `'A'` 形式字符常量 |
| 记录嵌套诊断 | Parser 保留诊断扩展，使非法记录嵌套能进入语义阶段报告 |
| 数组非法基类型诊断 | Parser 保留诊断扩展，使非法数组基类型能进入语义阶段报告 |
| MIPS 活动记录 | 使用静态槽位 + 调用保存/恢复模拟，满足当前 SNL 递归和嵌套过程样例 |
| 数组空间 | `.space 400`，覆盖课程样例规模 |
| 优化策略 | 保守优化，优先保证语义不变 |

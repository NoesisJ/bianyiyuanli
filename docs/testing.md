# 测试说明

本文说明测试样例、验证脚本和每个样例覆盖的功能点。测试目标是证明项目不是只跑通单个 demo，而是覆盖编译器各主要阶段和错误处理路径。

## 1. 测试入口

普通批量测试：

```bat
run_tests.bat
```

严格回归测试：

```bat
scripts\validate_all.bat
```

推荐使用严格回归测试作为最终验收依据。

## 2. run_tests.bat

`run_tests.bat` 做分阶段批量运行：

- 对 `tests\valid\*.snl` 执行 `snlc.exe all`。
- 对 `tests\lex_errors\*.snl` 执行 `snlc.exe lex`。
- 对 `tests\syntax_errors\*.snl` 执行 `snlc.exe parse-rd`。
- 对 `tests\semantic_errors\*.snl` 执行 `snlc.exe sema`。

该脚本适合快速生成 `output\` 下的文档和结果文件。

## 3. validate_all.bat

`scripts\validate_all.bat` 是严格验证脚本。它额外检查：

- 合法样例 `snlc.exe all` 必须成功。
- 生成的 `.asm` 必须能在 MARS 命令行中运行。
- MARS 输出必须与期望值完全一致。
- 错误样例必须在对应阶段返回失败。
- 错误输入执行 `mips` 必须失败，后端必须跳过。

最终输出：

```text
ALL VALIDATION PASSED
```

表示所有验证通过。

## 4. 合法样例

| 文件 | 覆盖点 | 期望输出 |
|---|---|---|
| `tests\valid\basic.snl` | 基本变量声明、赋值、表达式优先级、`write` | `11` |
| `tests\valid\char_extension.snl` | `char` 变量、`CHARC` 兼容扩展、ASCII 输出 | `65` |
| `tests\valid\array_lower_bound.snl` | 数组类型、非 1 下界、下界偏移修正 | `6` |
| `tests\valid\scope_shadow.snl` | 过程局部变量遮蔽全局变量、作用域限定名 | `2`、`1` |
| `tests\valid\structures.snl` | 类型声明、数组、记录、while、if、记录域访问 | `12` |
| `tests\valid\procedure_recursive.snl` | 过程调用、递归、全局变量更新 | `120` |
| `tests\valid\var_nested.snl` | 嵌套过程、外层变量访问、`VAR` 形参写回 | `7` |
| `tests\valid\io.snl` | `read`、`write`、MARS stdin | 输入 `5`，输出 `6` |

## 5. 词法错误样例

| 文件 | 错误类型 | 验证点 |
|---|---|---|
| `tests\lex_errors\illegal_char.snl` | 非法字符 | `@` 不在字符表内，应报告词法错误 |
| `tests\lex_errors\illegal_char_constant.snl` | 非法字符常量 | `'ab'` 多字符常量非法 |
| `tests\lex_errors\illegal_token.snl` | 非法 token | `12abc` 不能作为整数或标识符 |
| `tests\lex_errors\unclosed_comment.snl` | 未闭合注释 | `{` 后没有匹配 `}` |
| `tests\lex_errors\unmatched_comment_end.snl` | 孤立注释结束符 | `}` 没有对应注释开始符 |

运行示例：

```bat
snlc.exe lex tests\lex_errors\illegal_token.snl
```

应生成 `output\illegal_token.lex.errors.txt`，并返回非零状态码。

## 6. 语法错误样例

| 文件 | 错误类型 | 验证点 |
|---|---|---|
| `tests\syntax_errors\missing_end.snl` | 缺 `end` | 程序体未闭合 |
| `tests\syntax_errors\missing_endwh.snl` | 缺 `endwh` | while 语句未闭合 |
| `tests\syntax_errors\missing_fi.snl` | 缺 `fi` | if 语句未闭合 |
| `tests\syntax_errors\missing_rparen.snl` | 缺右括号 | `write(x` 未闭合 |
| `tests\syntax_errors\missing_semicolon.snl` | 缺分号 | 两条语句之间缺分隔符 |
| `tests\syntax_errors\trailing_semicolon.snl` | 多余尾随分号 | 最后一条语句后不允许多余分号 |
| `tests\syntax_errors\wrong_order.snl` | 声明/程序体顺序错误 | `var` 出现在程序体之后 |

运行示例：

```bat
snlc.exe parse-rd tests\syntax_errors\missing_fi.snl
```

应生成 `output\missing_fi.parse-rd.errors.txt`，并返回非零状态码。

## 7. 语义错误样例

| 文件 | 覆盖错误 |
|---|---|
| `tests\semantic_errors\array_record_errors.snl` | 数组越界、非数组下标访问、不存在记录域、非记录字段访问 |
| `tests\semantic_errors\duplicate_definition.snl` | 同一作用域重复定义 |
| `tests\semantic_errors\duplicate_param_local.snl` | 形参与局部变量重名 |
| `tests\semantic_errors\expression_type_errors.snl` | char 参与算术、赋值类型不兼容、条件操作数类型错误 |
| `tests\semantic_errors\forward_type_errors.snl` | 类型别名前向引用 |
| `tests\semantic_errors\procedure_call_errors.snl` | 参数数量错误、参数类型错误、`VAR` 实参不是变量、非过程调用 |
| `tests\semantic_errors\record_nested_errors.snl` | 记录域非法声明为记录类型、记录嵌套限制 |
| `tests\semantic_errors\type_constraint_errors.snl` | 数组基类型非法 |
| `tests\semantic_errors\undeclared_and_category.snl` | 未声明标识符、把类型名当变量使用 |

运行示例：

```bat
snlc.exe sema tests\semantic_errors\procedure_call_errors.snl
```

应生成：

- `output\procedure_call_errors.sema.errors.txt`
- `output\procedure_call_errors.symbols.csv`

并返回非零状态码。

## 8. MARS 运行验证

手动运行：

```bat
snlc.exe mips tests\valid\procedure_recursive.snl
java -jar "Mars for Compile 2022.jar" nc output\procedure_recursive.asm
```

期望输出：

```text
120
```

带输入样例：

```bat
snlc.exe mips tests\valid\io.snl
echo 5 | java -jar "Mars for Compile 2022.jar" nc output\io.asm
```

期望输出：

```text
6
```

## 9. 输出文件检查重点

答辩时建议挑一个合法样例和一个错误样例进行展示。

合法样例建议用 `structures.snl`：

- `output\structures.tokens.txt`：证明词法分析。
- `output\structures.rd.ast.svg`：证明语法树图形化。
- `output\structures.ll1.grammar.md`：证明 LL(1) 集合和分析表。
- `output\structures.symbols.csv`：证明符号表。
- `output\structures.ir.txt`：证明中间代码。
- `output\structures.opt.ir.txt`：证明优化。
- `output\structures.asm`：证明目标代码。

错误样例建议用 `procedure_call_errors.snl`：

- 能同时展示参数个数、参数类型、`VAR` 参数和非过程调用错误。

## 10. 新增测试的规则

新增合法样例：

1. 放入 `tests\valid\`。
2. 执行 `snlc.exe all tests\valid\<name>.snl`。
3. 如果要加入严格 MARS 验证，需要在 `scripts\validate_all.bat` 中新增 `call :run_snl` 和 `call :mars`。

新增词法错误样例：

1. 放入 `tests\lex_errors\`。
2. 确保 `snlc.exe lex <file>` 返回失败。

新增语法错误样例：

1. 放入 `tests\syntax_errors\`。
2. 确保 `snlc.exe parse-rd <file>` 返回失败。

新增语义错误样例：

1. 放入 `tests\semantic_errors\`。
2. 确保 `snlc.exe sema <file>` 返回失败。

## 11. 回归测试结论

当前测试集覆盖：

- 正确程序完整编译。
- MARS 实际运行。
- 词法错误定位。
- 语法错误恢复。
- 语义错误分类。
- 后端对错误输入的阻断。
- 数组、记录、过程、递归、嵌套过程、`VAR` 参数、I/O 等核心语言特性。

# 使用说明

本文说明 `snlc.exe` 的全部命令、输出文件和 MARS 运行方式。

## 1. 基本格式

```bat
snlc.exe <command> <input.snl>
```

示例：

```bat
snlc.exe all tests\valid\basic.snl
```

所有命令都会把结果输出到屏幕，并把文件写入 `output\`。输出文件名前缀来自输入文件名，不包含扩展名。例如 `tests\valid\basic.snl` 的输出前缀是 `output\basic`。

## 2. 命令列表

| 命令 | 运行阶段 | 主要输出 |
|---|---|---|
| `lex` | 词法分析 | Token 表、词法错误 |
| `parse-rd` | 递归下降语法分析 | RD AST、语法错误 |
| `parse-ll1` | LL(1) 语法分析 | 文法集合、分析表、分析轨迹、LL(1) AST |
| `sema` | 语义分析 | 语义错误、符号表 |
| `ir` | 前端 + 原始 IR | 原始四元式 |
| `opt` | 前端 + IR + 优化 | 优化后四元式 |
| `mips` | 前端 + IR + 优化 + 后端 | MIPS 汇编 |
| `all` | 全部阶段 | 全部文件 |

## 3. 常用命令示例

### 3.1 查看 Token

```bat
snlc.exe lex tests\valid\basic.snl
```

生成：

- `output\basic.tokens.txt`
- `output\basic.lex.errors.txt`

Token 表包含行列、词法类别和语义值。词法错误文件若无错误，会写入 `无错误。`。

### 3.2 递归下降语法树

```bat
snlc.exe parse-rd tests\valid\basic.snl
```

生成：

- `output\basic.rd.ast.txt`
- `output\basic.rd.ast.dot`
- `output\basic.rd.ast.svg`
- `output\basic.parse-rd.errors.txt`

`rd.ast.txt` 适合答辩中展示树形结构，`rd.ast.svg` 适合直接截图放入报告。

### 3.3 LL(1) 分析过程

```bat
snlc.exe parse-ll1 tests\valid\basic.snl
```

生成：

- `output\basic.ll1.grammar.md`
- `output\basic.ll1.trace.txt`
- `output\basic.ll1.ast.txt`
- `output\basic.ll1.ast.dot`
- `output\basic.ll1.ast.svg`
- `output\basic.parse-ll1.errors.txt`
- `output\basic.ll1.ast-consistency.txt`

`ll1.grammar.md` 包含产生式、FIRST、FOLLOW、PREDICT、LL(1) 表和冲突检查结果。`ll1.trace.txt` 记录每一步分析栈和输入位置。

### 3.4 语义分析和符号表

```bat
snlc.exe sema tests\valid\structures.snl
```

生成：

- `output\structures.sema.errors.txt`
- `output\structures.symbols.csv`

符号表 CSV 字段：

```text
scope,level,name,kind,type,offset,size,isRefParam,params
```

其中 `scope` 是作用域限定前缀，`params` 保存过程形参签名。

### 3.5 查看 IR

```bat
snlc.exe ir tests\valid\basic.snl
```

生成：

- `output\basic.ir.txt`
- `output\basic.opt.ir.txt`
- `output\basic.asm`

屏幕打印原始 IR。每条四元式格式为：

```text
编号: (op, arg1, arg2, result)
```

### 3.6 查看优化 IR

```bat
snlc.exe opt tests\valid\basic.snl
```

屏幕打印优化后 IR，并同样写出原始 IR、优化 IR 和 MIPS 汇编。可对比：

- `output\basic.ir.txt`
- `output\basic.opt.ir.txt`

观察常量折叠、公共表达式消除、死临时量删除等效果。

### 3.7 生成 MIPS

```bat
snlc.exe mips tests\valid\structures.snl
```

生成：

- `output\structures.asm`

如果源程序存在词法、语法或语义错误，命令会返回失败，并在 IR/ASM 文件中写入后端跳过说明。

### 3.8 一次性生成全部产物

```bat
snlc.exe all tests\valid\basic.snl
```

这是最适合答辩演示的命令，会生成所有阶段文件。

## 4. 输出文件后缀说明

| 后缀 | 含义 |
|---|---|
| `.tokens.txt` | Token 序列 |
| `.lex.errors.txt` | 词法错误 |
| `.rd.ast.txt` | 递归下降 AST 文本 |
| `.rd.ast.dot` | 递归下降 AST DOT |
| `.rd.ast.svg` | 递归下降 AST SVG |
| `.parse-rd.errors.txt` | 递归下降语法错误 |
| `.ll1.grammar.md` | LL(1) 文法报告 |
| `.ll1.trace.txt` | LL(1) 分析轨迹 |
| `.ll1.ast.txt` | LL(1) AST 文本 |
| `.ll1.ast.dot` | LL(1) AST DOT |
| `.ll1.ast.svg` | LL(1) AST SVG |
| `.ll1.ast-consistency.txt` | LL(1) 与 RD 输出对照信息 |
| `.symbols.csv` | 符号表 |
| `.sema.errors.txt` | 语义错误 |
| `.ir.txt` | 原始四元式 |
| `.opt.ir.txt` | 优化后四元式 |
| `.asm` | MIPS 汇编 |

## 5. MARS 使用

### 5.1 命令行运行

```bat
snlc.exe mips tests\valid\basic.snl
java -jar "Mars for Compile 2022.jar" nc output\basic.asm
```

期望输出：

```text
11
```

带输入的样例：

```bat
echo 5 | java -jar "Mars for Compile 2022.jar" nc output\io.asm
```

期望输出：

```text
6
```

### 5.2 GUI 运行

```bat
java -jar "Mars for Compile 2022.jar"
```

操作步骤：

1. 选择 `File -> Open`。
2. 打开 `output\<name>.asm`。
3. 点击 Assemble。
4. 点击 Run。
5. 查看 Run I/O 窗口。

## 6. 错误输入的使用方式

词法错误：

```bat
snlc.exe lex tests\lex_errors\illegal_token.snl
```

语法错误：

```bat
snlc.exe parse-rd tests\syntax_errors\missing_fi.snl
```

语义错误：

```bat
snlc.exe sema tests\semantic_errors\procedure_call_errors.snl
```

错误样例用于证明编译器不仅能处理正确程序，也能定位并报告错误。

## 7. 答辩演示建议

推荐演示顺序：

1. `snlc.exe all tests\valid\structures.snl`
2. 打开 `output\structures.tokens.txt` 展示词法结果。
3. 打开 `output\structures.rd.ast.svg` 展示语法树。
4. 打开 `output\structures.ll1.grammar.md` 展示 FIRST/FOLLOW/PREDICT/LL(1) 表。
5. 打开 `output\structures.symbols.csv` 展示符号表。
6. 对比 `output\structures.ir.txt` 和 `output\structures.opt.ir.txt`。
7. 运行 `java -jar "Mars for Compile 2022.jar" nc output\structures.asm` 展示结果 `12`。
8. 运行一个错误样例，例如 `snlc.exe sema tests\semantic_errors\array_record_errors.snl`。

## 8. 返回码约定

- 成功：返回 `0`。
- 当前阶段检测到错误：返回 `1`。
- 未捕获异常：返回 `2`。

`scripts\validate_all.bat` 依赖这个返回码约定判断测试是否通过。

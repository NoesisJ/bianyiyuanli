# SNL 编译器课程设计前置分析

本文用于答辩中的“需求分析与总体方案”部分。内容以 `项目要求.md` 为基准，并严格对应当前代码实现。完整 FIRST、FOLLOW、PREDICT 和 LL(1) 表由程序运行时自动导出到 `output\<name>.ll1.grammar.md`。

## 1. 项目目标

项目目标是实现一个 Windows 本地可运行的 SNL 编译器，输入 `.snl` 源程序，输出完整编译过程产物，并最终生成可在 MARS 中运行的 32 位 MIPS 汇编。

必须覆盖的阶段如下：

1. 词法分析：生成 Token 序列和词法错误。
2. 递归下降语法分析：生成语法树和语法错误。
3. LL(1) 语法分析：生成 FIRST/FOLLOW/PREDICT/分析表、分析轨迹和语法树。
4. 语义分析：生成语义错误和符号表。
5. 中间代码生成：生成四元式 IR。
6. 中间代码优化：生成优化后四元式。
7. 目标代码生成：生成 MARS 可运行的 32 位 MIPS 汇编。

当前统一命令行入口为 `snlc.exe`，支持 `lex`、`parse-rd`、`parse-ll1`、`sema`、`ir`、`opt`、`mips`、`all`。

## 2. SNL 语言理解

SNL 是一个教学型结构化语言，整体类似简化 Pascal。当前实现支持以下语言能力：

- 程序由程序头、声明部分和程序体组成。
- 程序头形式为 `program ID`。
- 声明部分按类型声明、变量声明、过程声明的顺序出现。
- 类型支持 `integer`、`char`、`array`、`record` 和已声明类型名。
- 变量声明形式为 `TypeDef ID, ID, ...;`。
- 过程声明支持参数、局部声明、内层过程和过程体。
- 过程可以嵌套定义，也可以递归调用。
- 语句支持赋值、条件、循环、输入、输出、返回和过程调用。
- 表达式支持算术表达式和关系表达式。
- 主程序体和过程体使用 `begin ... end`。
- 主程序最后以 `.` 结束。
- 语句序列用分号分隔，最后一条语句后不加分号；多余尾随分号会作为语法错误报告。

## 3. 总体架构

编译流水线如下：

```text
source
  -> Lexer
  -> Token[]
  -> ParserRD / LL1Parser
  -> AST
  -> SemanticAnalyzer
  -> Quad IR
  -> Optimizer
  -> MipsGenerator
  -> .asm
```

核心设计原则：

- 前端错误不阻止同阶段尽量继续收集错误，但会阻断后端真实生成。
- AST 是递归下降、语义分析和 IR 生成的统一结构。
- LL(1) 分析独立构造语法树和分析轨迹，用于证明文法分析表过程。
- IR 使用四元式作为前后端分界，优化器只处理四元式。
- MIPS 后端优先保证可运行和语义正确，而不是追求复杂寄存器分配。

## 4. 文法确认

实现采用 `项目要求.md` 中校正后的 106 条 SNL 文法。代码中 `GrammarInfo::build()` 按编号登记产生式，并自动计算 FIRST、FOLLOW、PREDICT 和 LL(1) 表。

关键文法入口：

```text
Program      ::= ProgramHead DeclarePart ProgramBody .
ProgramHead  ::= PROGRAM ProgramName
DeclarePart  ::= TypeDecPart VarDecPart ProcDeclPart
ProgramBody  ::= BEGIN StmList END
Stm          ::= ConditionalStm | LoopStm | InputStm | OutputStm | ReturnStm | ID AssCall
Factor       ::= ( Exp ) | INTC | Variable
```

当前实现添加一个兼容扩展：

```text
Factor ::= CHARC
```

扩展理由：需求中的词法字符表包含字符起始/结束符 `'`，但主文法未给出字符常量产生式。为支持 `char` 类型完整编译，Lexer 识别 `'A'` 形式的单字符常量，LL(1) 文法登记扩展产生式。该扩展不会破坏原文法；不使用字符常量的 SNL 程序仍按原 106 条主文法处理。

## 5. Token 设计

Token 结构定义在 `src/main.cpp`：

```cpp
struct Token {
    int line;
    int column;
    LexType lex;
    string sem;
    string file;
};
```

字段含义：

- `line`：源程序行号，对应课程要求的 `LineShow`。
- `column`：列号，便于定位错误。
- `lex`：词法类别，对应 `LexType` 枚举。
- `sem`：语义/附加信息，例如标识符名称、整数文本、字符值。
- `file`：源文件名，用于错误报告。

`LexType` 覆盖：

- 保留字：`PROGRAM`、`TYPE`、`VAR`、`PROCEDURE`、`BEGIN`、`END`、`ARRAY`、`OF`、`RECORD`、`IF`、`THEN`、`ELSE`、`FI`、`WHILE`、`DO`、`ENDWH`、`READ`、`WRITE`、`RETURN`、`INTEGER`、`CHAR`。
- 普通单词：`ID`、`INTC`、`CHARC`。
- 运算符和界符：`+ - * / < = ( ) [ ] . ; ,`。
- 双字符符号：`:=`、`..`。
- 特殊类别：`EOF`、`ERROR`。

保留字处理方式是先按标识符 DFA 识别，再查 `keywordMap()` 转成对应保留字。由于保留字只由小写字母组成，`Program`、`Integer` 这类大小写不匹配文本会被当作普通 `ID`。

## 6. 字符表和词法 DFA

词法器支持：

- 字母：`a-z`、`A-Z`。
- 数字：`0-9`。
- 空白：空格、制表符、CRLF/LF。
- 单字符界符：`+ - * / < = ( ) [ ] . ; ,`。
- 双字符界符：`:=`、`..`。
- 注释：`{ ... }`。
- 字符常量：`'A'` 形式的单字符。

DFA 风格体现在 `Lexer::scan()`：

- 初态根据当前字符分类进入标识符、整数、注释、字符常量、界符或错误分支。
- 标识符状态持续读取字母或数字，结束后查保留字表。
- 整数状态持续读取数字；若后接字母，则报告非法 token 并跳过完整片段。
- `{` 进入注释扫描，直到 `}` 或 EOF；EOF 前未闭合则报错。
- `'` 进入字符常量扫描，只接受一个字符后跟结束 `'`。
- `:` 只有后接 `=` 才合法。
- `.` 后接 `.` 时识别数组界限符，否则识别程序终止符。

错误恢复策略是报告当前错误后移动到下一个合理扫描点，尽量继续生成后续 Token。

## 7. AST 设计

AST 统一结构如下：

```cpp
struct AstNode {
    string kind;
    string value;
    int line;
    vector<shared_ptr<AstNode>> children;
};
```

设计理由：

- `kind` 表示节点类别，便于语义分析按类型分派。
- `value` 保存附加值，例如标识符名、操作符、常量。
- `line` 用于语义错误定位。
- `children` 表示树结构，适配递归下降和 LL(1) 输出。

主要节点：

| 节点 | 含义 |
|---|---|
| `ProK` | 程序根节点 |
| `PheadK` | 程序头 |
| `DeclareK` | 声明部分 |
| `TypeK` | 类型声明集合 |
| `VarK` | 变量声明集合 |
| `ProcK` | 过程声明集合 |
| `ProcDecK` | 单个过程声明 |
| `StmLK` | 程序体/过程体语句块 |
| `StmList` | 语句序列 |
| `AssignK` | 赋值语句 |
| `IfK` | 条件语句 |
| `WhileK` | 循环语句 |
| `ReadK` | 输入语句 |
| `WriteK` | 输出语句 |
| `ReturnK` | 返回语句 |
| `CallK` | 过程调用 |
| `Op` | 二元表达式 |
| `Const` | 整数常量 |
| `CharConst` | 字符常量 |
| `IdV` | 变量引用 |
| `Index` | 数组下标访问 |
| `Field` | 记录域访问 |

AST 输出三种格式：

- `*.ast.txt`：层次文本，便于阅读和答辩展示。
- `*.ast.dot`：Graphviz DOT，便于外部工具处理。
- `*.ast.svg`：程序内部生成的 SVG，可直接打开。

## 8. LL(1) 设计

`GrammarInfo` 保存：

- `productions`：产生式列表。
- `nonterminals`：非终结符集合。
- `terminals`：终结符集合。
- `first`：FIRST 集。
- `follow`：FOLLOW 集。
- `predict`：PREDICT 集。
- `table`：LL(1) 分析表。
- `conflicts`：表冲突列表。

算法：

1. 登记产生式。
2. 从产生式右部识别终结符和非终结符。
3. 迭代计算 FIRST，直到不再变化。
4. 以 `$` 加入 `FOLLOW(Program)`，迭代传播 FOLLOW。
5. 对每条产生式计算 PREDICT。
6. 用 `(非终结符, 终结符) -> 产生式编号` 构造 LL(1) 表。
7. 若同一格出现多个产生式，则记录冲突。

`LL1Parser` 使用标准栈式分析：

- 初始栈为 `$ Program`。
- 栈顶是终结符时，与当前输入 Token 匹配。
- 栈顶是非终结符时，查 LL(1) 表选择产生式。
- 对产生式右部逆序压栈。
- 每一步把分析栈、栈顶符号、输入位置写入 trace。
- 同步构造 LL(1) 树，用于输出 `ll1.ast.*`。

完整结果见 `output\<name>.ll1.grammar.md` 和 `output\<name>.ll1.trace.txt`。

## 9. 符号表设计

语义分析使用嵌套作用域树：

```cpp
struct Scope {
    string name;
    string prefix;
    int level;
    Scope *parent;
    map<string, Symbol> symbols;
    vector<unique_ptr<Scope>> children;
    int nextOffset;
};
```

每个符号项包含：

```cpp
struct Symbol {
    string name;
    SymbolKind kind;
    TypePtr type;
    int level;
    int offset;
    int size;
    bool isRefParam;
    string qname;
    vector<ParamInfo> params;
};
```

符号类别：

- `Type`：类型名。
- `Var`：普通变量。
- `Proc`：过程名。
- `Param`：形参。
- `Field`：记录域。

作用域规则：

- 同一作用域内不允许重复定义。
- 查找标识符时从当前作用域向外层作用域逐级查找。
- 局部变量和形参可以遮蔽外层同名变量。
- 过程名登记在父作用域，过程体创建子作用域。
- 记录域存在于类型内部字段表，不直接污染过程作用域。

符号表导出为 `output\<name>.symbols.csv`。

## 10. 类型和语义规则

内部类型 `TypeKind` 包括：

- `Integer`
- `Char`
- `Bool`：内部类型，仅用于关系表达式结果。
- `Array`
- `Record`
- `Unknown`：错误恢复用。
- `Void`

当前语义检查覆盖：

- 重复定义。
- 未声明标识符。
- 类型名、变量名、过程名类别错误。
- 类型别名前向引用。
- 数组上下界错误。
- 数组基类型必须是 `integer` 或 `char`。
- 记录域重复。
- 记录域不能声明为记录类型，即禁止记录嵌套。
- 数组访问对象必须为数组。
- 数组下标必须为 `integer`。
- 常量下标越界。
- 记录访问对象必须为记录。
- 记录域必须存在。
- 记录域数组访问合法性。
- 赋值左端必须是变量。
- 赋值左右类型兼容。
- 算术运算两侧必须为 `integer`，结果为 `integer`。
- 关系运算两侧必须为 `integer`，结果为内部 `Bool`。
- `if` / `while` 条件必须为内部 `Bool`。
- 过程调用对象必须是过程。
- 实参数量必须与形参数量一致。
- 实参类型必须与形参类型一致。
- `VAR` 形参必须传入变量，不能传常量或表达式。

## 11. IR 设计

四元式结构：

```cpp
struct Quad {
    string op;
    string arg1;
    string arg2;
    string result;
};
```

核心操作：

| op | 含义 |
|---|---|
| `:=` | 赋值 |
| `+ - * /` | 算术运算 |
| `< =` | 关系运算，结果为 0/1 |
| `label` | 标签 |
| `jmp` | 无条件跳转 |
| `jz` | 条件为 0 跳转 |
| `read` | 输入 |
| `write` | 输出 |
| `param` | 实参传递 |
| `call` | 过程调用 |
| `return` | 返回 |
| `halt` | 程序结束 |
| `proc` | 过程元数据 |

IR 命名策略：

- 全局变量：`global.x`。
- 过程局部变量：`global.p.x`。
- 嵌套过程变量：`global.outer.inner.x`。
- 数组访问：`global.a[i]`。
- 记录域访问：`global.r.f`。
- 记录域数组访问：`global.r.f[i]`。

数组下界转换在 `IRGenerator::adjustedIndex()` 完成。例如 `array [3..5] of integer` 的 `a[3]` 会转换为偏移 `0`。

## 12. 优化设计

优化器对四元式执行多轮保守优化：

1. 常量传播和常量折叠：把可静态求值的运算改为赋值常量。
2. 代数化简：处理 `x+0`、`0+x`、`x-0`、`x*0`、`x*1`、`x/1`。
3. 公共子表达式消除：在单个线性基本块内复用相同纯表达式。
4. 循环不变式外提：识别简单 `label ... jmp label` 循环，把不依赖循环内赋值的纯运算移到循环前。
5. 不可达代码删除：删除 `jmp`、`return`、`halt` 后直到下一个入口标签前的代码。
6. 死临时量删除：删除结果为未使用临时变量的纯计算。

保守边界：

- 遇到标签、跳转、调用、返回、输入时清空相关优化状态。
- 不跨复杂控制流传播常量。
- 不删除写普通变量、数组元素、I/O 或控制流的四元式。

## 13. MIPS 运行时设计

目标代码为 MARS 可运行的 32 位 MIPS。相关约束：

- MIPS 是 RISC 架构。
- 指令长度固定为 32 位，即 4 字节。
- 整型和地址按 word 访问，数组元素按 4 字节对齐。
- 栈从高地址向低地址增长。
- 使用寄存器 `$t0-$t9` 作为临时寄存器，`$a0` 用于 syscall 参数，`$v0` 用于 syscall 编号和读取返回值，`$ra` 用于返回地址。

后端策略：

- 所有源级变量和临时变量放在 `.data` 静态槽位。
- 普通变量分配 `.word 0`。
- 数组变量分配 `.space 400`。
- 表达式计算固定使用 `$t0`、`$t1`、`$t2`。
- 数组访问使用基址寻址：`base + index * 4`。
- 立即数使用 `li`。
- 普通变量装载/存储使用 `lw` / `sw`。
- 条件跳转使用 `beq $t0, $zero, label`。
- 过程调用使用 `jal`，返回使用 `jr $ra`。

过程调用方案：

1. 根据 `proc` 四元式登记过程形参和局部变量槽位。
2. 调用前保存被调过程形参槽和局部槽，避免递归覆盖。
3. 将实参值复制到形参槽。
4. 保存 `$ra` 后执行 `jal`。
5. 返回后恢复 `$ra`。
6. 若存在 `VAR` 形参，把形参槽值写回实参变量。
7. 恢复被调过程形参槽和局部槽。

该方案使用“静态作用域限定名 + 调用保存/恢复槽位”模拟教学编译器中的活动记录。它不是完整工业级栈帧分配，但能正确支持当前 SNL 的递归、嵌套过程、外层变量访问和 `VAR` 参数写回。

I/O 使用 MARS syscall：

| syscall | 作用 |
|---|---|
| `5` | 读取整数 |
| `1` | 输出整数 |
| `4` | 输出字符串，当前用于换行 |
| `10` | 退出程序 |

## 14. 目录结构规划

```text
.
├── src\main.cpp
├── CMakeLists.txt
├── build.bat
├── run_tests.bat
├── scripts\
│   ├── validate_all.bat
│   └── run_mars_basic.bat
├── tests\
│   ├── valid\
│   ├── lex_errors\
│   ├── syntax_errors\
│   └── semantic_errors\
├── docs\
├── output\
├── README.md
├── 项目要求.md
├── 编译原理课程设计.pdf
├── 编译程序的设计与实现(书稿电子版)JPG.pdf
└── Mars for Compile 2022.jar
```

## 15. 测试规划

测试分为四类：

- 合法样例：覆盖基础语句、表达式、数组、记录、过程、递归、嵌套过程、`VAR` 参数、I/O。
- 词法错误：覆盖非法字符、非法 token、未闭合注释、孤立注释结束符、非法字符常量。
- 语法错误：覆盖缺少 `end`、`fi`、`endwh`、右括号、分号、尾随分号、声明顺序错误。
- 语义错误：覆盖重复定义、未声明、类别错误、数组/记录错误、类型约束、过程调用错误、表达式类型错误、前向类型引用、形参与局部重名。

严格验证脚本 `scripts\validate_all.bat` 把前端报错、后端阻断和 MARS 运行结果合并为一次回归测试。

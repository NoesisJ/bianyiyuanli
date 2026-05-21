# 详细设计说明

本文按 `src/main.cpp` 的真实代码结构说明各模块职责、关键数据结构、算法细节和答辩时应重点解释的实现选择。

## 1. 单文件实现结构

项目主体放在 `src/main.cpp`。单文件不是简化实现，而是为了课程设计交付和 Windows 编译方便，把所有核心阶段集中在一个翻译单元内。

代码从上到下大致分为：

1. 通用工具函数。
2. 错误结构、Token 枚举和 Token 结构。
3. 词法分析器 `Lexer`。
4. AST 结构和 AST 文本/DOT/SVG 输出。
5. 递归下降语法分析器 `ParserRD`。
6. LL(1) 文法结构 `GrammarInfo`。
7. LL(1) 栈式分析器 `LL1Parser`。
8. 类型系统、符号表和语义分析器 `SemanticAnalyzer`。
9. 四元式结构和 IR 生成器 `IRGenerator`。
10. 优化器 `Optimizer`。
11. MIPS 后端 `MipsGenerator`。
12. 编译流水线和命令行入口。

## 2. 通用工具

### 文件读写

- `readTextFile(path)`：以二进制方式读取文件，避免 Windows 文本模式对换行产生隐式转换。
- `writeTextFile(path, text)`：写出文本并自动创建父目录。
- `ensureDir(path)`：使用 `_mkdir` 创建目录，兼容较老 MinGW。

### 文本处理

- `isIntegerLiteral(s)`：判断 IR 操作数是否是整数字面量，优化器和 MIPS 后端共享。
- `xmlEscape(s)`：为 SVG 转义特殊字符。
- `dotEscape(s)`：为 DOT 标签转义特殊字符。
- `sanitizeLabel(s)`：把 IR 名字转换为合法 MIPS 标签，例如 `global.x` 转成 `global_x`。

## 3. 错误表示

错误统一用 `CompileError` 表示：

```cpp
struct CompileError {
    string file;
    int line;
    int column;
    string type;
    string fragment;
    string message;
};
```

设计点：

- 词法、语法、语义三类错误都用同一个结构，输出格式一致。
- `fragment` 保存出错片段，便于答辩展示错误定位能力。
- `type` 是错误分类，`message` 是中文可读说明。

## 4. 词法分析器 Lexer

### 输入输出

输入是源代码字符串和文件名，输出是 `vector<Token>`，错误通过 `getErrors()` 取出。

Token 示例：

```text
1:1    PROGRAM      program
1:9    ID           demo
```

### 扫描流程

`Lexer::scan()` 是主循环：

1. 跳过空白并维护行列号。
2. 遇到字母进入标识符/保留字扫描。
3. 遇到数字进入整数扫描。
4. 遇到 `{` 进入注释扫描。
5. 遇到 `'` 进入字符常量扫描。
6. 遇到界符生成对应 Token。
7. 遇到非法字符生成词法错误并继续。

### 保留字处理

标识符先按 `<标识符> ::= 字母 { 字母 | 数字 }` 扫描，然后查 `keywordMap()`。查到则转换为保留字 Token，查不到保留为 `ID`。

### 注释处理

注释形如 `{ ... }`。`skipComment()` 持续读取到 `}`。如果 EOF 前仍未闭合，报告“未闭合注释”。孤立的 `}` 不是合法单词，会报告“注释结束符不匹配”。

### 字符常量

`scanCharConstant()` 支持单字符常量，例如 `'A'`。合法时产生 `CHARC`，其 `sem` 保存字符本身。非法情况包括：

- 空字符常量。
- 多字符常量，例如 `'ab'`。
- 缺少结束单引号。

### 错误恢复

词法错误不会立即终止扫描。数字开头非法 token 会跳过完整字母数字片段，注释错误会跳到 EOF，非法字符会跳过当前字符。这样可以收集更多错误。

## 5. AST 和可视化

### AST 节点

```cpp
struct AstNode {
    string kind;
    string value;
    int line;
    vector<shared_ptr<AstNode>> children;
};
```

AST 用 `shared_ptr` 管理，便于各阶段传递和递归构造。

### 输出格式

- `astText()`：递归输出缩进树。
- `astDot()`：输出 Graphviz DOT。
- `astSvg()`：内部计算简单树布局，输出 SVG。

SVG 布局算法：

1. `assignSvgLayout()` 递归分配叶子序号和深度。
2. 内部节点位置取子节点横坐标平均值。
3. `svgEdges()` 输出边。
4. `svgNodes()` 输出节点矩形和标签。

优点是不依赖外部 Graphviz，可直接在 Windows 环境生成图形。

## 6. 递归下降语法分析器 ParserRD

### 基础方法

- `current()`：当前 Token。
- `advance()`：消费当前 Token。
- `match(type)`：当前 Token 匹配时消费。
- `expect(type, context)`：期望某类型 Token，不匹配则记录语法错误。
- `typeStart()`：判断是否是类型定义起始符号。
- `stmStart()`：判断是否是语句起始符号。

### 主要递归函数

| 函数 | 对应文法/功能 |
|---|---|
| `parseProgram()` | `Program` |
| `parseProgramHead()` | 程序头 |
| `parseDeclarePart()` | 声明部分 |
| `parseTypeDecPart()` | 类型声明 |
| `parseTypeDef()` | 类型定义 |
| `parseArrayType()` | 数组类型 |
| `parseRecType()` | 记录类型 |
| `parseVarDecPart()` | 变量声明 |
| `parseProcDeclPart()` | 过程声明部分 |
| `parseProcDec()` | 单个过程声明 |
| `parseParamList()` | 形参列表 |
| `parseProgramBody()` | `begin ... end` |
| `parseStmList()` | 语句序列 |
| `parseStm()` | 单条语句 |
| `parseIdStartedStm()` | ID 开头的赋值/调用分派 |
| `parseVariableFromName()` | 变量、数组、记录域访问 |
| `parseRelExp()` | 关系表达式 |
| `parseExp()` | 加减表达式 |
| `parseTerm()` | 乘除表达式 |
| `parseFactor()` | 因子 |

### 赋值和调用分派

文法中 `Stm ::= ID AssCall`，所以看到 `ID` 后需要根据下一个符号判断：

- 后续为 `(`：过程调用。
- 后续为 `[ . :=` 或空变量后 `:=`：赋值。

`parseIdStartedStm()` 负责这个分派。

### 表达式优先级

表达式文法是右递归结构：

```text
Exp  ::= Term OtherTerm
Term ::= Factor OtherFactor
```

实现中 `parseExp()` 先解析 `Term`，再处理 `+/-`；`parseTerm()` 先解析 `Factor`，再处理 `*//`。因此乘除优先于加减。关系表达式由 `parseRelExp()` 包装，生成 `<` 或 `=` 的 `Op` 节点。

### 错误恢复

语法分析不会在第一次错误处退出。`parseStmList()` 使用停止符集合，例如 `END`、`ELSE`、`FI`、`ENDWH`，遇到缺失结构时尽量同步到合理位置，继续分析后续语句。

## 7. LL(1) 文法和分析器

### GrammarInfo

`GrammarInfo::build()` 登记全部产生式。后续 `finish()` 完成集合计算和表构造。

`firstOfSequence(seq)` 用于计算右部符号串 FIRST。若所有符号可推出空，则结果包含 `EPS`。

### FIRST 计算

对每条产生式 `A ::= α`：

- 把 `FIRST(α) - {EPS}` 加入 `FIRST(A)`。
- 若 `α` 可推出空，把 `EPS` 加入 `FIRST(A)`。
- 迭代直到没有集合变化。

### FOLLOW 计算

对产生式中每个非终结符 `B`：

- 若 `A ::= α B β`，把 `FIRST(β) - {EPS}` 加入 `FOLLOW(B)`。
- 若 `β` 可空，则把 `FOLLOW(A)` 加入 `FOLLOW(B)`。
- 初始把 `$` 加入 `FOLLOW(Program)`。

### PREDICT 和分析表

对产生式 `A ::= α`：

- 若 `FIRST(α)` 不含 `EPS`，`PREDICT = FIRST(α)`。
- 若含 `EPS`，`PREDICT = FIRST(α) - {EPS} + FOLLOW(A)`。

分析表用 `(A, terminal)` 映射到产生式编号。出现多个产生式则记录冲突。

### LL1Parser

`LL1Parser::parse()` 维护符号栈和 AST 节点栈。分析过程：

1. 栈顶是终结符：与输入 Token 对应符号匹配。
2. 栈顶是非终结符：查表得到产生式，创建子节点并逆序压栈。
3. 栈顶为 `EPS`：跳过。
4. 出错时记录错误并推进输入，避免死循环。

输出：

- `*.ll1.grammar.md`
- `*.ll1.trace.txt`
- `*.ll1.ast.txt`
- `*.ll1.ast.dot`
- `*.ll1.ast.svg`

## 8. 语义分析器 SemanticAnalyzer

### 类型系统

`TypeInfo` 保存类型：

- `kind`：类型种类。
- `name`：类型名。
- `low/high`：数组上下界。
- `elem`：数组元素类型。
- `fields`：记录字段表。
- `size`：占用字节数。

数组大小按元素数量乘元素大小计算。基本类型按 4 字节处理，便于 MIPS word 对齐。

### 声明处理

`analyzeDeclarePart()` 分三步：

1. `analyzeTypeK()`：登记类型声明。
2. `analyzeVarK()`：登记变量声明。
3. `analyzeProcK()`：登记过程名和形参签名。

过程体随后由 `analyzeProc()` 创建子作用域，先定义形参，再分析局部声明和语句体。

### 类型解析

`resolveType()` 处理：

- `BaseType`：返回内置 `integer` 或 `char`。
- `TypeName`：查找用户定义类型。
- `ArrayType`：解析上下界和元素类型。
- `RecordType`：构建字段表。

这里集中检查数组基类型限制、数组上下界、记录域重复、记录嵌套。

### 表达式和变量检查

`analyzeVariable()` 按访问链逐层检查：

- 基础 ID 必须是变量或形参。
- `Index` 要求当前类型为数组，下标为 integer。
- 常量下标会做静态越界检查。
- `Field` 要求当前类型为记录，字段存在。
- 字段后数组访问要求字段类型为数组。

`analyzeExp()` 检查：

- `Const` 是 integer。
- `CharConst` 是 char。
- `Op` 的算术运算要求 integer。
- `<`、`=` 关系运算要求 integer，结果为内部 bool。

### 过程调用检查

`analyzeCall()` 检查：

- 被调用标识符存在。
- 被调用对象是过程。
- 实参数量等于形参数量。
- 每个实参类型与形参类型一致。
- `VAR` 形参要求实参是变量。

## 9. IRGenerator

### 环境结构

IR 生成器有自己的轻量环境 `Env`：

- `parent`：外层环境。
- `prefix`：当前作用域限定名前缀。
- `vars`：变量表。
- `types`：类型表。
- `procs`：过程表。
- `localSlots`：当前过程局部变量槽位。

语义分析已经验证合法性，IR 阶段主要负责把名字和结构访问降为四元式可表示形式。

### 生成顺序

`generate()` 生成全局程序：

1. 建立全局环境。
2. 扫描全局声明。
3. 输出 `jmp main_start`，避免顺序执行过程代码。
4. 生成所有过程代码。
5. 输出 `main_start` 标签。
6. 生成主程序语句。
7. 输出 `halt`。

过程生成类似：

1. 建立过程环境。
2. 登记形参。
3. 扫描局部声明和嵌套过程名。
4. 输出 `proc` 元数据。
5. 生成嵌套过程。
6. 输出当前过程标签。
7. 生成过程体。
8. 输出 `return`。

### 控制流

- `if`：生成 `jz elseLabel`、then 分支、`jmp endLabel`、else 分支、end 标签。
- `while`：生成 begin 标签、条件、`jz endLabel`、循环体、回跳 begin、end 标签。

### 复合变量

`genVar()` 把 AST 变量访问转换为 IR 名称：

- `x` -> `global.x`
- `a[i]` -> `global.a[i-low]`
- `r.f` -> `global.r.f`
- `r.f[i]` -> `global.r.f[i-low]`

若下标是常量，编译期直接减去数组下界。若下标是表达式，生成临时变量保存 `idx - low`。

## 10. Optimizer

优化器只处理四元式，不回写 AST。

### 常量传播和折叠

维护 `map<string,string> constants`。遇到 `x := 3` 记录 `x=3`，后续使用 `x` 时替换为 `3`。若纯运算两个操作数都是整数，则直接求值。

遇到标签、跳转、调用、返回、输入时清空常量表，避免跨控制流错误传播。

### 公共子表达式

在一个基本块内用 `op|arg1|arg2` 作为键。如果相同表达式已经出现，则当前运算改写为对旧结果的赋值。

### 循环不变式外提

只识别简单形式：

```text
label L
  ...
jmp L
```

若循环体内某条纯运算的两个操作数都不在循环体内被赋值，则移动到循环标签前。

### 不可达代码和死临时量

`unreachableElimination()` 删除 `jmp`、`return`、`halt` 后直到下一个 `label` 或 `proc` 的顺序代码。

`deadTempElimination()` 删除结果为未使用临时变量的纯计算或赋值，不删除有副作用语句。

## 11. MipsGenerator

### 数据段

后端先 `collect()` 扫描所有四元式，收集需要在 `.data` 声明的变量：

- 普通变量：`.word 0`
- 数组变量：`.space 400`
- 换行字符串：`__newline`
- 返回值槽：`__ret`

### 操作数装载和存储

`load(op, reg)`：

- 空操作数：`move reg, $zero`
- 整数字面量：`li reg, imm`
- 数组元素：`la base`、装载下标、左移 2 位、加地址、`lw`
- 普通变量：`lw reg, label`

`store(reg, op)` 与 `load` 对称。

### 运算映射

| IR op | MIPS |
|---|---|
| `+` | `add` |
| `-` | `sub` |
| `*` | `mul` |
| `/` | `div` + `mflo` |
| `<` | `slt` |
| `=` | `sub` + `sltiu` |

### 控制流映射

- `label` -> MIPS 标签。
- `jmp` -> `j label`。
- `jz` -> `beq value, $zero, label`。
- `halt` -> syscall 10。

### 过程调用

当前后端没有把局部变量真正放进栈帧，而是使用静态槽位并在调用时保存/恢复被调过程的槽位。这是一个简化活动记录：

- `$ra` 入栈保存。
- 被调过程的形参槽和局部槽入栈保存。
- 实参值复制到形参槽。
- `jal` 进入过程。
- 返回后把 `VAR` 形参写回实参。
- 恢复形参槽和局部槽。

这种方式能支持递归，因为每次调用都会保存当前槽位值，返回时恢复外层调用状态。

## 12. 编译流水线

`PipelineResult` 保存完整阶段结果：

- tokens
- lexErrors
- ast
- parseErrors
- semaErrors
- ir
- optIr
- asmText
- backendGenerated

`runPipeline()` 执行：

1. 读取源文件。
2. 词法分析。
3. 递归下降语法分析。
4. 语义分析。
5. 若前端存在错误，返回并跳过后端。
6. 生成 IR。
7. 优化 IR。
8. 生成 MIPS。

命令层负责把结果写入 `output\`。

## 13. 命令设计

| 命令 | 函数 | 作用 |
|---|---|---|
| `lex` | `commandLex` | 输出 Token 和词法错误 |
| `parse-rd` | `commandParseRD` | 输出递归下降 AST 和语法错误 |
| `parse-ll1` | `commandParseLL1` | 输出 LL(1) 文法表、轨迹和 AST |
| `sema` | `commandSema` | 输出语义错误和符号表 |
| `ir` | `commandIr(false)` | 输出原始 IR |
| `opt` | `commandIr(true)` | 输出优化 IR |
| `mips` | `commandIr(true, true)` | 输出 MIPS 汇编 |
| `all` | `commandAll` | 输出全部阶段产物 |

## 14. 设计边界

需要在答辩中明确：

- `CHARC` 是兼容扩展，不是主文法强制内容。
- MIPS 后端是教学型简化活动记录，不是工业级栈帧和寄存器分配。
- 数组 `.space 400` 是课程样例规模下的固定空间策略。
- 优化器采取保守策略，避免跨复杂控制流产生错误。
- 错误输入会生成占位后端文件，明确说明后端被跳过。

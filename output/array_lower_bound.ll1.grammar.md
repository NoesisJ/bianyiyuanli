# LL(1) 文法分析结果

## FIRST

| 非终结符 | FIRST |
|---|---|
|ActParamList|(, CHARC, EPS, ID, INTC|
|ActParamMore|,, EPS|
|AddOp|+, -|
|ArrayType|ARRAY|
|AssCall|(, ., :=, [|
|AssignmentRest|., :=, [|
|BaseType|CHAR, INTEGER|
|CallStmRest|(|
|CmpOp|<, =|
|ConditionalStm|IF|
|DeclarePart|EPS, PROCEDURE, TYPE, VAR|
|Exp|(, CHARC, ID, INTC|
|Factor|(, CHARC, ID, INTC|
|FidMore|,, EPS|
|FieldDecList|ARRAY, CHAR, INTEGER|
|FieldDecMore|ARRAY, CHAR, EPS, INTEGER|
|FieldVar|ID|
|FieldVarMore|EPS, [|
|FormList|ID|
|IdList|ID|
|IdMore|,, EPS|
|InputStm|READ|
|Invar|ID|
|LoopStm|WHILE|
|Low|INTC|
|MultOp|*, /|
|OtherFactor|*, /, EPS|
|OtherRelE|<, =|
|OtherTerm|+, -, EPS|
|OutputStm|WRITE|
|Param|ARRAY, CHAR, ID, INTEGER, RECORD, VAR|
|ParamDecList|ARRAY, CHAR, ID, INTEGER, RECORD, VAR|
|ParamList|ARRAY, CHAR, EPS, ID, INTEGER, RECORD, VAR|
|ParamMore|;, EPS|
|ProcBody|BEGIN|
|ProcDec|PROCEDURE|
|ProcDecMore|EPS, PROCEDURE|
|ProcDecPart|EPS, PROCEDURE, TYPE, VAR|
|ProcDeclPart|EPS, PROCEDURE|
|ProcName|ID|
|Program|PROGRAM|
|ProgramBody|BEGIN|
|ProgramHead|PROGRAM|
|ProgramName|ID|
|RecType|RECORD|
|RelExp|(, CHARC, ID, INTC|
|ReturnStm|RETURN|
|ReturnStmTail|(, EPS|
|Stm|ID, IF, READ, RETURN, WHILE, WRITE|
|StmList|ID, IF, READ, RETURN, WHILE, WRITE|
|StmMore|;, EPS|
|StructureType|ARRAY, RECORD|
|Term|(, CHARC, ID, INTC|
|Top|INTC|
|TypeDec|TYPE|
|TypeDecList|ID|
|TypeDecMore|EPS, ID|
|TypeDecPart|EPS, TYPE|
|TypeDef|ARRAY, CHAR, ID, INTEGER, RECORD|
|TypeId|ID|
|VarDec|VAR|
|VarDecList|ARRAY, CHAR, ID, INTEGER, RECORD|
|VarDecMore|ARRAY, CHAR, EPS, ID, INTEGER, RECORD|
|VarDecPart|EPS, VAR|
|VarIdList|ID|
|VarIdMore|,, EPS|
|VariMore|., EPS, [|
|Variable|ID|

## FOLLOW

| 非终结符 | FOLLOW |
|---|---|
|ActParamList|)|
|ActParamMore|)|
|AddOp|(, CHARC, ID, INTC|
|ArrayType|;, ID|
|AssCall|;, ELSE, END, ENDWH, FI|
|AssignmentRest|;, ELSE, END, ENDWH, FI|
|BaseType|;, ID|
|CallStmRest|;, ELSE, END, ENDWH, FI|
|CmpOp|(, CHARC, ID, INTC|
|ConditionalStm|;, ELSE, END, ENDWH, FI|
|DeclarePart|BEGIN|
|Exp|), ,, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|Factor|), *, +, ,, -, /, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|FidMore|), ;|
|FieldDecList|END|
|FieldDecMore|END|
|FieldVar|), *, +, ,, -, /, :=, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|FieldVarMore|), *, +, ,, -, /, :=, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|FormList|), ;|
|IdList|;|
|IdMore|;|
|InputStm|;, ELSE, END, ENDWH, FI|
|Invar|)|
|LoopStm|;, ELSE, END, ENDWH, FI|
|Low|..|
|MultOp|(, CHARC, ID, INTC|
|OtherFactor|), +, ,, -, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|OtherRelE|DO, THEN|
|OtherTerm|), ,, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|OutputStm|;, ELSE, END, ENDWH, FI|
|Param|), ;|
|ParamDecList|)|
|ParamList|)|
|ParamMore|)|
|ProcBody|BEGIN, PROCEDURE|
|ProcDec|BEGIN|
|ProcDecMore|BEGIN|
|ProcDecPart|BEGIN|
|ProcDeclPart|BEGIN|
|ProcName|(|
|Program|$|
|ProgramBody|., BEGIN, PROCEDURE|
|ProgramHead|BEGIN, PROCEDURE, TYPE, VAR|
|ProgramName|BEGIN, PROCEDURE, TYPE, VAR|
|RecType|;, ID|
|RelExp|DO, THEN|
|ReturnStm|;, ELSE, END, ENDWH, FI|
|ReturnStmTail|;, ELSE, END, ENDWH, FI|
|Stm|;, ELSE, END, ENDWH, FI|
|StmList|ELSE, END, ENDWH, FI|
|StmMore|ELSE, END, ENDWH, FI|
|StructureType|;, ID|
|Term|), +, ,, -, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|Top|]|
|TypeDec|BEGIN, PROCEDURE, VAR|
|TypeDecList|BEGIN, PROCEDURE, VAR|
|TypeDecMore|BEGIN, PROCEDURE, VAR|
|TypeDecPart|BEGIN, PROCEDURE, VAR|
|TypeDef|;, ID|
|TypeId|=|
|VarDec|BEGIN, PROCEDURE|
|VarDecList|BEGIN, PROCEDURE|
|VarDecMore|BEGIN, PROCEDURE|
|VarDecPart|BEGIN, PROCEDURE|
|VarIdList|;|
|VarIdMore|;|
|VariMore|), *, +, ,, -, /, :=, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|Variable|), *, +, ,, -, /, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|

## PREDICT

| # | 产生式 | PREDICT |
|---|---|---|
|1|Program ::= ProgramHead DeclarePart ProgramBody . |PROGRAM|
|2|ProgramHead ::= PROGRAM ProgramName |PROGRAM|
|3|ProgramName ::= ID |ID|
|4|DeclarePart ::= TypeDecPart VarDecPart ProcDeclPart |BEGIN, PROCEDURE, TYPE, VAR|
|5|TypeDecPart ::= EPS |BEGIN, PROCEDURE, VAR|
|6|TypeDecPart ::= TypeDec |TYPE|
|7|TypeDec ::= TYPE TypeDecList |TYPE|
|8|TypeDecList ::= TypeId = TypeDef ; TypeDecMore |ID|
|9|TypeDecMore ::= EPS |BEGIN, PROCEDURE, VAR|
|10|TypeDecMore ::= TypeDecList |ID|
|11|TypeId ::= ID |ID|
|12|TypeDef ::= BaseType |CHAR, INTEGER|
|13|TypeDef ::= StructureType |ARRAY, RECORD|
|14|TypeDef ::= ID |ID|
|15|BaseType ::= INTEGER |INTEGER|
|16|BaseType ::= CHAR |CHAR|
|17|StructureType ::= ArrayType |ARRAY|
|18|StructureType ::= RecType |RECORD|
|19|ArrayType ::= ARRAY [ Low .. Top ] OF BaseType |ARRAY|
|20|Low ::= INTC |INTC|
|21|Top ::= INTC |INTC|
|22|RecType ::= RECORD FieldDecList END |RECORD|
|23|FieldDecList ::= BaseType IdList ; FieldDecMore |CHAR, INTEGER|
|24|FieldDecList ::= ArrayType IdList ; FieldDecMore |ARRAY|
|25|FieldDecMore ::= EPS |END|
|26|FieldDecMore ::= FieldDecList |ARRAY, CHAR, INTEGER|
|27|IdList ::= ID IdMore |ID|
|28|IdMore ::= EPS |;|
|29|IdMore ::= , IdList |,|
|30|VarDecPart ::= EPS |BEGIN, PROCEDURE|
|31|VarDecPart ::= VarDec |VAR|
|32|VarDec ::= VAR VarDecList |VAR|
|33|VarDecList ::= TypeDef VarIdList ; VarDecMore |ARRAY, CHAR, ID, INTEGER, RECORD|
|34|VarDecMore ::= EPS |BEGIN, PROCEDURE|
|35|VarDecMore ::= VarDecList |ARRAY, CHAR, ID, INTEGER, RECORD|
|36|VarIdList ::= ID VarIdMore |ID|
|37|VarIdMore ::= EPS |;|
|38|VarIdMore ::= , VarIdList |,|
|39|ProcDeclPart ::= EPS |BEGIN|
|40|ProcDeclPart ::= ProcDec |PROCEDURE|
|41|ProcDec ::= PROCEDURE ProcName ( ParamList ) ; ProcDecPart ProcBody ProcDecMore |PROCEDURE|
|42|ProcDecMore ::= EPS |BEGIN|
|43|ProcDecMore ::= ProcDec |PROCEDURE|
|44|ProcName ::= ID |ID|
|45|ParamList ::= EPS |)|
|46|ParamList ::= ParamDecList |ARRAY, CHAR, ID, INTEGER, RECORD, VAR|
|47|ParamDecList ::= Param ParamMore |ARRAY, CHAR, ID, INTEGER, RECORD, VAR|
|48|ParamMore ::= EPS |)|
|49|ParamMore ::= ; ParamDecList |;|
|50|Param ::= TypeDef FormList |ARRAY, CHAR, ID, INTEGER, RECORD|
|51|Param ::= VAR TypeDef FormList |VAR|
|52|FormList ::= ID FidMore |ID|
|53|FidMore ::= EPS |), ;|
|54|FidMore ::= , FormList |,|
|55|ProcDecPart ::= DeclarePart |BEGIN, PROCEDURE, TYPE, VAR|
|56|ProcBody ::= ProgramBody |BEGIN|
|57|ProgramBody ::= BEGIN StmList END |BEGIN|
|58|StmList ::= Stm StmMore |ID, IF, READ, RETURN, WHILE, WRITE|
|59|StmMore ::= EPS |ELSE, END, ENDWH, FI|
|60|StmMore ::= ; StmList |;|
|61|Stm ::= ConditionalStm |IF|
|62|Stm ::= LoopStm |WHILE|
|63|Stm ::= InputStm |READ|
|64|Stm ::= OutputStm |WRITE|
|65|Stm ::= ReturnStm |RETURN|
|66|Stm ::= ID AssCall |ID|
|67|AssCall ::= AssignmentRest |., :=, [|
|68|AssCall ::= CallStmRest |(|
|69|AssignmentRest ::= VariMore := Exp |., :=, [|
|70|ConditionalStm ::= IF RelExp THEN StmList ELSE StmList FI |IF|
|71|LoopStm ::= WHILE RelExp DO StmList ENDWH |WHILE|
|72|InputStm ::= READ ( Invar ) |READ|
|73|Invar ::= ID |ID|
|74|OutputStm ::= WRITE ( Exp ) |WRITE|
|75|ReturnStm ::= RETURN ReturnStmTail |RETURN|
|76|ReturnStmTail ::= EPS |;, ELSE, END, ENDWH, FI|
|77|ReturnStmTail ::= ( Exp ) |(|
|78|CallStmRest ::= ( ActParamList ) |(|
|79|ActParamList ::= EPS |)|
|80|ActParamList ::= Exp ActParamMore |(, CHARC, ID, INTC|
|81|ActParamMore ::= EPS |)|
|82|ActParamMore ::= , ActParamList |,|
|83|RelExp ::= Exp OtherRelE |(, CHARC, ID, INTC|
|84|OtherRelE ::= CmpOp Exp |<, =|
|85|Exp ::= Term OtherTerm |(, CHARC, ID, INTC|
|86|OtherTerm ::= EPS |), ,, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|87|OtherTerm ::= AddOp Exp |+, -|
|88|Term ::= Factor OtherFactor |(, CHARC, ID, INTC|
|89|OtherFactor ::= EPS |), +, ,, -, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|90|OtherFactor ::= MultOp Term |*, /|
|91|Factor ::= ( Exp ) |(|
|92|Factor ::= INTC |INTC|
|93|Factor ::= Variable |ID|
|94|Variable ::= ID VariMore |ID|
|95|VariMore ::= EPS |), *, +, ,, -, /, :=, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|96|VariMore ::= [ Exp ] |[|
|97|VariMore ::= . FieldVar |.|
|98|FieldVar ::= ID FieldVarMore |ID|
|99|FieldVarMore ::= EPS |), *, +, ,, -, /, :=, ;, <, =, DO, ELSE, END, ENDWH, FI, THEN, ]|
|100|FieldVarMore ::= [ Exp ] |[|
|101|CmpOp ::= < |<|
|102|CmpOp ::= = |=|
|103|AddOp ::= + |+|
|104|AddOp ::= - |-|
|105|MultOp ::= * |*|
|106|MultOp ::= / |/|
|107|Factor ::= CHARC |CHARC|

## LL(1) 冲突检查

未发现冲突。

## LL(1) 分析表

| 非终结符 | 输入符号 | 产生式编号 |
|---|---|---|
|ActParamList|(|80|
|ActParamList|)|79|
|ActParamList|CHARC|80|
|ActParamList|ID|80|
|ActParamList|INTC|80|
|ActParamMore|)|81|
|ActParamMore|,|82|
|AddOp|+|103|
|AddOp|-|104|
|ArrayType|ARRAY|19|
|AssCall|(|68|
|AssCall|.|67|
|AssCall|:=|67|
|AssCall|[|67|
|AssignmentRest|.|69|
|AssignmentRest|:=|69|
|AssignmentRest|[|69|
|BaseType|CHAR|16|
|BaseType|INTEGER|15|
|CallStmRest|(|78|
|CmpOp|<|101|
|CmpOp|=|102|
|ConditionalStm|IF|70|
|DeclarePart|BEGIN|4|
|DeclarePart|PROCEDURE|4|
|DeclarePart|TYPE|4|
|DeclarePart|VAR|4|
|Exp|(|85|
|Exp|CHARC|85|
|Exp|ID|85|
|Exp|INTC|85|
|Factor|(|91|
|Factor|CHARC|107|
|Factor|ID|93|
|Factor|INTC|92|
|FidMore|)|53|
|FidMore|,|54|
|FidMore|;|53|
|FieldDecList|ARRAY|24|
|FieldDecList|CHAR|23|
|FieldDecList|INTEGER|23|
|FieldDecMore|ARRAY|26|
|FieldDecMore|CHAR|26|
|FieldDecMore|END|25|
|FieldDecMore|INTEGER|26|
|FieldVar|ID|98|
|FieldVarMore|)|99|
|FieldVarMore|*|99|
|FieldVarMore|+|99|
|FieldVarMore|,|99|
|FieldVarMore|-|99|
|FieldVarMore|/|99|
|FieldVarMore|:=|99|
|FieldVarMore|;|99|
|FieldVarMore|<|99|
|FieldVarMore|=|99|
|FieldVarMore|DO|99|
|FieldVarMore|ELSE|99|
|FieldVarMore|END|99|
|FieldVarMore|ENDWH|99|
|FieldVarMore|FI|99|
|FieldVarMore|THEN|99|
|FieldVarMore|[|100|
|FieldVarMore|]|99|
|FormList|ID|52|
|IdList|ID|27|
|IdMore|,|29|
|IdMore|;|28|
|InputStm|READ|72|
|Invar|ID|73|
|LoopStm|WHILE|71|
|Low|INTC|20|
|MultOp|*|105|
|MultOp|/|106|
|OtherFactor|)|89|
|OtherFactor|*|90|
|OtherFactor|+|89|
|OtherFactor|,|89|
|OtherFactor|-|89|
|OtherFactor|/|90|
|OtherFactor|;|89|
|OtherFactor|<|89|
|OtherFactor|=|89|
|OtherFactor|DO|89|
|OtherFactor|ELSE|89|
|OtherFactor|END|89|
|OtherFactor|ENDWH|89|
|OtherFactor|FI|89|
|OtherFactor|THEN|89|
|OtherFactor|]|89|
|OtherRelE|<|84|
|OtherRelE|=|84|
|OtherTerm|)|86|
|OtherTerm|+|87|
|OtherTerm|,|86|
|OtherTerm|-|87|
|OtherTerm|;|86|
|OtherTerm|<|86|
|OtherTerm|=|86|
|OtherTerm|DO|86|
|OtherTerm|ELSE|86|
|OtherTerm|END|86|
|OtherTerm|ENDWH|86|
|OtherTerm|FI|86|
|OtherTerm|THEN|86|
|OtherTerm|]|86|
|OutputStm|WRITE|74|
|Param|ARRAY|50|
|Param|CHAR|50|
|Param|ID|50|
|Param|INTEGER|50|
|Param|RECORD|50|
|Param|VAR|51|
|ParamDecList|ARRAY|47|
|ParamDecList|CHAR|47|
|ParamDecList|ID|47|
|ParamDecList|INTEGER|47|
|ParamDecList|RECORD|47|
|ParamDecList|VAR|47|
|ParamList|)|45|
|ParamList|ARRAY|46|
|ParamList|CHAR|46|
|ParamList|ID|46|
|ParamList|INTEGER|46|
|ParamList|RECORD|46|
|ParamList|VAR|46|
|ParamMore|)|48|
|ParamMore|;|49|
|ProcBody|BEGIN|56|
|ProcDec|PROCEDURE|41|
|ProcDecMore|BEGIN|42|
|ProcDecMore|PROCEDURE|43|
|ProcDecPart|BEGIN|55|
|ProcDecPart|PROCEDURE|55|
|ProcDecPart|TYPE|55|
|ProcDecPart|VAR|55|
|ProcDeclPart|BEGIN|39|
|ProcDeclPart|PROCEDURE|40|
|ProcName|ID|44|
|Program|PROGRAM|1|
|ProgramBody|BEGIN|57|
|ProgramHead|PROGRAM|2|
|ProgramName|ID|3|
|RecType|RECORD|22|
|RelExp|(|83|
|RelExp|CHARC|83|
|RelExp|ID|83|
|RelExp|INTC|83|
|ReturnStm|RETURN|75|
|ReturnStmTail|(|77|
|ReturnStmTail|;|76|
|ReturnStmTail|ELSE|76|
|ReturnStmTail|END|76|
|ReturnStmTail|ENDWH|76|
|ReturnStmTail|FI|76|
|Stm|ID|66|
|Stm|IF|61|
|Stm|READ|63|
|Stm|RETURN|65|
|Stm|WHILE|62|
|Stm|WRITE|64|
|StmList|ID|58|
|StmList|IF|58|
|StmList|READ|58|
|StmList|RETURN|58|
|StmList|WHILE|58|
|StmList|WRITE|58|
|StmMore|;|60|
|StmMore|ELSE|59|
|StmMore|END|59|
|StmMore|ENDWH|59|
|StmMore|FI|59|
|StructureType|ARRAY|17|
|StructureType|RECORD|18|
|Term|(|88|
|Term|CHARC|88|
|Term|ID|88|
|Term|INTC|88|
|Top|INTC|21|
|TypeDec|TYPE|7|
|TypeDecList|ID|8|
|TypeDecMore|BEGIN|9|
|TypeDecMore|ID|10|
|TypeDecMore|PROCEDURE|9|
|TypeDecMore|VAR|9|
|TypeDecPart|BEGIN|5|
|TypeDecPart|PROCEDURE|5|
|TypeDecPart|TYPE|6|
|TypeDecPart|VAR|5|
|TypeDef|ARRAY|13|
|TypeDef|CHAR|12|
|TypeDef|ID|14|
|TypeDef|INTEGER|12|
|TypeDef|RECORD|13|
|TypeId|ID|11|
|VarDec|VAR|32|
|VarDecList|ARRAY|33|
|VarDecList|CHAR|33|
|VarDecList|ID|33|
|VarDecList|INTEGER|33|
|VarDecList|RECORD|33|
|VarDecMore|ARRAY|35|
|VarDecMore|BEGIN|34|
|VarDecMore|CHAR|35|
|VarDecMore|ID|35|
|VarDecMore|INTEGER|35|
|VarDecMore|PROCEDURE|34|
|VarDecMore|RECORD|35|
|VarDecPart|BEGIN|30|
|VarDecPart|PROCEDURE|30|
|VarDecPart|VAR|31|
|VarIdList|ID|36|
|VarIdMore|,|38|
|VarIdMore|;|37|
|VariMore|)|95|
|VariMore|*|95|
|VariMore|+|95|
|VariMore|,|95|
|VariMore|-|95|
|VariMore|.|97|
|VariMore|/|95|
|VariMore|:=|95|
|VariMore|;|95|
|VariMore|<|95|
|VariMore|=|95|
|VariMore|DO|95|
|VariMore|ELSE|95|
|VariMore|END|95|
|VariMore|ENDWH|95|
|VariMore|FI|95|
|VariMore|THEN|95|
|VariMore|[|96|
|VariMore|]|95|
|Variable|ID|94|

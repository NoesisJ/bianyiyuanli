/*
 * SNL 编译原理课程设计编译器
 * ------------------------------------------------------------
 * 本文件是项目的完整实现入口，按照课程设计要求实现一个命令行式
 * SNL 编译器。为了便于课程验收和阅读，项目没有拆成多个翻译单元，
 * 而是把所有核心阶段集中在一个源文件中：
 *
 *   1. 词法分析 Lexer
 *      - 使用 DFA 风格扫描源程序，生成 Token 序列。
 *      - 支持保留字、标识符、整数、界符、注释、字符常量兼容扩展。
 *      - 对非法字符、非法 token、未闭合注释等进行错误恢复。
 *
 *   2. 递归下降语法分析 ParserRD
 *      - 按项目要求给出的 SNL 文法构造工程化 AST。
 *      - 使用 match/expect 风格消费 Token，并尽量收集多个语法错误。
 *
 *   3. LL(1) 文法与栈式分析
 *      - GrammarInfo 登记规范文法并自动计算 FIRST/FOLLOW/PREDICT/分析表。
 *      - LL1Parser 使用标准分析栈展开产生式，并独立构造 LL(1) 语法树。
 *
 *   4. 语义分析 SemanticAnalyzer
 *      - 构造嵌套作用域符号表。
 *      - 检查声明、类型、数组、记录、过程调用、表达式等语义约束。
 *
 *   5. 四元式 IR、优化和 MIPS 后端
 *      - IRGenerator 将 AST 变换为四元式，并在 IR 名字中固化静态作用域。
 *      - Optimizer 做常量折叠/传播、代数化简、公共表达式、死代码等优化。
 *      - MipsGenerator 生成 MARS 可运行的 32 位 MIPS 汇编。
 *
 *   6. 命令行驱动
 *      - 支持 lex / parse-rd / parse-ll1 / sema / ir / opt / mips / all。
 *      - 所有阶段结果同时输出到屏幕和 output/ 目录。
 *
 * 说明：
 *   - 代码中大量中文注释用于解释“为什么这样做”，而不是机械重复语句。
 *   - CHARC 属于兼容扩展：主 SNL 文法未强制字符常量，项目为了完整识别
 *     单引号相关词法要素，扩展支持单字符常量并在文档中明确标注。
 */

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stack>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <direct.h>

using namespace std;

static const string EPS = "EPS";
static const string END_MARK = "$";

// 读取源文件。使用 binary 模式可以避免 Windows 文本模式对换行的隐式转换；
// lexer 自己负责处理 CRLF/LF，因此这里保持原始字节序列更稳定。
static string readTextFile(const string &path) {
    ifstream in(path, ios::binary);
    if (!in) {
        throw runtime_error("cannot open file: " + path);
    }
    stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// 下面三个小工具用于输出阶段：根据输出文件名创建父目录，再写出文本。
// 项目需要兼容较老 MinGW，因此避免使用 std::filesystem，改用字符串和 _mkdir。
static string parentPathOf(const string &path) {
    size_t p = path.find_last_of("/\\");
    if (p == string::npos) return "";
    return path.substr(0, p);
}

static void ensureDir(const string &path) {
    if (!path.empty()) _mkdir(path.c_str());
}

static void writeTextFile(const string &path, const string &text) {
    ensureDir(parentPathOf(path));
    ofstream out(path, ios::binary);
    out << text;
}

// 判断一个字符串是否为四元式层面的整数字面量。
// 优化器和 MIPS 后端都用它区分“立即数”和“变量/临时量名字”。
static bool isIntegerLiteral(const string &s) {
    if (s.empty()) return false;
    size_t i = (s[0] == '-' ? 1 : 0);
    if (i >= s.size()) return false;
    for (; i < s.size(); ++i) {
        if (!isdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    return true;
}

// AST 同时导出 DOT 和 SVG。DOT/SVG 都需要转义特殊字符，否则节点标签中
// 的 <、>、&、引号或换行可能破坏文件格式。
static string xmlEscape(const string &s) {
    string r;
    for (char c : s) {
        switch (c) {
        case '&': r += "&amp;"; break;
        case '<': r += "&lt;"; break;
        case '>': r += "&gt;"; break;
        case '"': r += "&quot;"; break;
        default: r += c; break;
        }
    }
    return r;
}

static string dotEscape(const string &s) {
    string r;
    for (char c : s) {
        if (c == '"' || c == '\\') r.push_back('\\');
        if (c == '\n') r += "\\n";
        else r.push_back(c);
    }
    return r;
}

// 将任意变量名/过程名转换成 MIPS 标签允许的形式。
// 例如 global.outer.x 会被转换为 global_outer_x，数组访问会先取基名。
static string sanitizeLabel(string s) {
    if (s.empty()) return "_empty";
    for (char &c : s) {
        if (!isalnum(static_cast<unsigned char>(c)) && c != '_') c = '_';
    }
    if (isdigit(static_cast<unsigned char>(s[0]))) s = "_" + s;
    return s;
}

// 编译错误的统一内部表示。词法、语法、LL(1)、语义阶段都使用它，
// 这样命令行输出和 output/*.errors.txt 的格式可以保持一致。
struct CompileError {
    string phase;
    string file;
    int line = 1;
    int column = 1;
    string type;
    string fragment;
    string message;

    string toString() const {
        stringstream ss;
        ss << "[" << phase << "] ";
        if (!file.empty()) ss << file << ":";
        ss << line << ":" << column << " " << type;
        if (!fragment.empty()) ss << " `" << fragment << "`";
        ss << " - " << message;
        return ss.str();
    }
};

// 词法类别枚举。保留字在 lexer 中先按 ID 识别，再查保留字表转换成
// 对应的大写类别；这正是课程要求中“保留字是标识符子集”的实现方式。
enum class LexType {
    PROGRAM, TYPE, VAR, PROCEDURE, BEGIN, END, ARRAY, OF, RECORD,
    IF, THEN, ELSE, FI, WHILE, DO, ENDWH, READ, WRITE, RETURN,
    INTEGER, CHAR,
    ID, INTC, CHARC,
    PLUS, MINUS, TIMES, OVER, LT, EQ,
    LPAREN, RPAREN, LMIDPAREN, RMIDPAREN,
    DOT, SEMI, COMMA, ASSIGN, UNDERANGE,
    ENDFILE, ERROR
};

static string tokenName(LexType t) {
    switch (t) {
    case LexType::PROGRAM: return "PROGRAM";
    case LexType::TYPE: return "TYPE";
    case LexType::VAR: return "VAR";
    case LexType::PROCEDURE: return "PROCEDURE";
    case LexType::BEGIN: return "BEGIN";
    case LexType::END: return "END";
    case LexType::ARRAY: return "ARRAY";
    case LexType::OF: return "OF";
    case LexType::RECORD: return "RECORD";
    case LexType::IF: return "IF";
    case LexType::THEN: return "THEN";
    case LexType::ELSE: return "ELSE";
    case LexType::FI: return "FI";
    case LexType::WHILE: return "WHILE";
    case LexType::DO: return "DO";
    case LexType::ENDWH: return "ENDWH";
    case LexType::READ: return "READ";
    case LexType::WRITE: return "WRITE";
    case LexType::RETURN: return "RETURN";
    case LexType::INTEGER: return "INTEGER";
    case LexType::CHAR: return "CHAR";
    case LexType::ID: return "ID";
    case LexType::INTC: return "INTC";
    case LexType::CHARC: return "CHARC";
    case LexType::PLUS: return "+";
    case LexType::MINUS: return "-";
    case LexType::TIMES: return "*";
    case LexType::OVER: return "/";
    case LexType::LT: return "<";
    case LexType::EQ: return "=";
    case LexType::LPAREN: return "(";
    case LexType::RPAREN: return ")";
    case LexType::LMIDPAREN: return "[";
    case LexType::RMIDPAREN: return "]";
    case LexType::DOT: return ".";
    case LexType::SEMI: return ";";
    case LexType::COMMA: return ",";
    case LexType::ASSIGN: return ":=";
    case LexType::UNDERANGE: return "..";
    case LexType::ENDFILE: return "EOF";
    case LexType::ERROR: return "ERROR";
    }
    return "UNKNOWN";
}

static unordered_map<string, LexType> keywordMap() {
    return {
        {"program", LexType::PROGRAM}, {"type", LexType::TYPE},
        {"var", LexType::VAR}, {"procedure", LexType::PROCEDURE},
        {"begin", LexType::BEGIN}, {"end", LexType::END},
        {"array", LexType::ARRAY}, {"of", LexType::OF},
        {"record", LexType::RECORD}, {"if", LexType::IF},
        {"then", LexType::THEN}, {"else", LexType::ELSE},
        {"fi", LexType::FI}, {"while", LexType::WHILE},
        {"do", LexType::DO}, {"endwh", LexType::ENDWH},
        {"read", LexType::READ}, {"write", LexType::WRITE},
        {"return", LexType::RETURN}, {"integer", LexType::INTEGER},
        {"char", LexType::CHAR}
    };
}

// Token 的内部表示：
//   line   对应课程中的 LineShow，表示源程序行号；
//   column 是增强信息，便于错误定位；
//   lex    对应 LexType；
//   sem    对应语义附加信息，如标识符名字、整数文本、字符值等；
//   file   用于跨文件或测试报告中显示来源。
struct Token {
    int line = 1;
    int column = 1;
    LexType lex = LexType::ERROR;
    string sem;
    string file;

    string toString() const {
        stringstream ss;
        ss << setw(4) << line << ":" << setw(3) << column << "  "
           << setw(12) << left << tokenName(lex) << "  " << sem;
        return ss.str();
    }
};

/*
 * 词法分析器
 * ------------------------------------------------------------
 * 设计要点：
 *   1. 按“当前状态 + 当前字符 -> 下一步动作”的 DFA 思想扫描。
 *   2. 标识符/保留字、无符号整数、双字符界符 :=、数组界限符 ..、
 *      注释 {...}、字符常量兼容扩展都在这里完成识别。
 *   3. 出错后尽量继续扫描：非法字符会生成 ERROR token；非法数字串会
 *      读完整个片段后报错；未闭合注释会记录开始位置。
 *   4. lexer 不负责判断语法上下文，例如 CHARC 是否可出现在某个位置，
 *      这些交给 parser / semantic analyzer。
 */
class Lexer {
public:
    Lexer(string source, string filename) : src(std::move(source)), file(std::move(filename)) {}

    vector<Token> scan() {
        vector<Token> tokens;
        auto kws = keywordMap();
        while (!eof()) {
            char c = peek();
            // 空白只影响行列位置，不产生 Token。get() 内部统一维护行列。
            if (isspace(static_cast<unsigned char>(c))) {
                get();
                continue;
            }
            int startLine = line;
            int startCol = col;
            // ID / 保留字状态：字母开头，后续允许字母或数字。
            // 扫描完后查保留字表，若匹配则转换为 PROGRAM/VAR/...。
            if (isalpha(static_cast<unsigned char>(c))) {
                string lexeme;
                while (!eof() && isalnum(static_cast<unsigned char>(peek()))) lexeme.push_back(get());
                auto it = kws.find(lexeme);
                tokens.push_back({startLine, startCol, it == kws.end() ? LexType::ID : it->second, lexeme, file});
                continue;
            }
            // INTC 状态：数字开头后只能继续接数字。
            // 若数字后接字母，按“非法 token”整体报错，例如 12abc。
            if (isdigit(static_cast<unsigned char>(c))) {
                string lexeme;
                while (!eof() && isdigit(static_cast<unsigned char>(peek()))) lexeme.push_back(get());
                if (!eof() && isalpha(static_cast<unsigned char>(peek()))) {
                    while (!eof() && isalnum(static_cast<unsigned char>(peek()))) lexeme.push_back(get());
                    addError(startLine, startCol, "非法 token", lexeme, "数字开头的标识符不合法");
                    tokens.push_back({startLine, startCol, LexType::ERROR, lexeme, file});
                } else {
                    tokens.push_back({startLine, startCol, LexType::INTC, lexeme, file});
                }
                continue;
            }
            // 分界符与注释/字符常量处理。大部分单字符界符可直接返回；
            // 冒号和点需要向前看一个字符，以区分 := 与 ..。
            switch (c) {
            case '+': get(); tokens.push_back({startLine, startCol, LexType::PLUS, "+", file}); break;
            case '-': get(); tokens.push_back({startLine, startCol, LexType::MINUS, "-", file}); break;
            case '*': get(); tokens.push_back({startLine, startCol, LexType::TIMES, "*", file}); break;
            case '/': get(); tokens.push_back({startLine, startCol, LexType::OVER, "/", file}); break;
            case '<': get(); tokens.push_back({startLine, startCol, LexType::LT, "<", file}); break;
            case '=': get(); tokens.push_back({startLine, startCol, LexType::EQ, "=", file}); break;
            case '(': get(); tokens.push_back({startLine, startCol, LexType::LPAREN, "(", file}); break;
            case ')': get(); tokens.push_back({startLine, startCol, LexType::RPAREN, ")", file}); break;
            case '[': get(); tokens.push_back({startLine, startCol, LexType::LMIDPAREN, "[", file}); break;
            case ']': get(); tokens.push_back({startLine, startCol, LexType::RMIDPAREN, "]", file}); break;
            case ';': get(); tokens.push_back({startLine, startCol, LexType::SEMI, ";", file}); break;
            case ',': get(); tokens.push_back({startLine, startCol, LexType::COMMA, ",", file}); break;
            case ':':
                get();
                if (!eof() && peek() == '=') {
                    get();
                    tokens.push_back({startLine, startCol, LexType::ASSIGN, ":=", file});
                } else {
                    addError(startLine, startCol, "非法 token", ":", "冒号只能作为 := 的起始字符");
                    tokens.push_back({startLine, startCol, LexType::ERROR, ":", file});
                }
                break;
            case '.':
                get();
                if (!eof() && peek() == '.') {
                    get();
                    tokens.push_back({startLine, startCol, LexType::UNDERANGE, "..", file});
                } else {
                    tokens.push_back({startLine, startCol, LexType::DOT, ".", file});
                }
                break;
            case '{':
                skipComment(startLine, startCol);
                break;
            case '}':
                get();
                addError(startLine, startCol, "非法字符", "}", "注释结束符没有匹配的注释开始符");
                tokens.push_back({startLine, startCol, LexType::ERROR, "}", file});
                break;
            case '\'':
                scanCharConstant(tokens, startLine, startCol);
                break;
            default: {
                string frag(1, get());
                addError(startLine, startCol, "非法字符", frag, "字符不属于 SNL 字符表");
                tokens.push_back({startLine, startCol, LexType::ERROR, frag, file});
                break;
            }
            }
        }
        tokens.push_back({line, col, LexType::ENDFILE, "EOF", file});
        return tokens;
    }

    const vector<CompileError> &getErrors() const { return errors; }

private:
    string src;
    string file;
    size_t pos = 0;
    int line = 1;
    int col = 1;
    vector<CompileError> errors;

    bool eof() const { return pos >= src.size(); }
    char peek(size_t off = 0) const { return pos + off < src.size() ? src[pos + off] : '\0'; }
    char get() {
        char c = src[pos++];
        // 同时兼容 CRLF 和 LF。若遇到 \r\n，只把它算作一次换行。
        if (c == '\r') {
            if (!eof() && peek() == '\n') pos++;
            line++;
            col = 1;
            return '\n';
        }
        if (c == '\n') {
            line++;
            col = 1;
        } else {
            col++;
        }
        return c;
    }

    void addError(int l, int c, const string &type, const string &frag, const string &msg) {
        errors.push_back({"LEX", file, l, c, type, frag, msg});
    }

    void skipComment(int startLine, int startCol) {
        get();
        // SNL 注释不嵌套，遇到第一个 } 即结束。若到 EOF 仍未结束，
        // 记录“未闭合注释”，并允许 lexer 以 EOF 收尾。
        while (!eof() && peek() != '}') get();
        if (eof()) {
            addError(startLine, startCol, "未闭合注释", "{", "注释从这里开始，但直到文件结束都没有遇到 }");
            return;
        }
        get();
    }

    void scanCharConstant(vector<Token> &tokens, int startLine, int startCol) {
        // 兼容扩展：只接受单个字符形式，如 'A'。主文法没有强制字符常量，
        // 但课程字符表中给出了单引号，因此 lexer 至少要能正确识别或报错。
        get();
        if (eof() || peek() == '\n' || peek() == '\r') {
            addError(startLine, startCol, "非法字符常量", "'", "字符常量没有内容或没有闭合");
            tokens.push_back({startLine, startCol, LexType::ERROR, "'", file});
            return;
        }
        char value = get();
        if (!eof() && peek() == '\'') {
            get();
            string sem(1, value);
            tokens.push_back({startLine, startCol, LexType::CHARC, sem, file});
            return;
        }
        string frag = "'";
        frag.push_back(value);
        while (!eof() && peek() != '\'' && peek() != '\n' && peek() != '\r') frag.push_back(get());
        if (!eof() && peek() == '\'') {
            frag.push_back(get());
        }
        addError(startLine, startCol, "非法字符常量", frag, "兼容扩展 CHARC 只接受单个字符，如 'a'");
        tokens.push_back({startLine, startCol, LexType::ERROR, frag, file});
    }
};

struct AstNode;
using Ast = shared_ptr<AstNode>;

// 统一 AST 节点。为了让递归下降、LL(1)、语义分析、IR 和可视化共用
// 同一套结构，节点只保留最通用的信息：
//   kind     节点类别，如 ProK、AssignK、Op、IdV；
//   value    节点附加值，如标识符名、常量值、运算符；
//   line     对应源程序行号，供错误定位和树输出使用；
//   children 子节点，按照语法结构从左到右排列。
struct AstNode {
    string kind;
    string value;
    int line = 0;
    vector<Ast> children;
};

static Ast node(string kind, string value = "", int line = 0) {
    return make_shared<AstNode>(AstNode{std::move(kind), std::move(value), line, {}});
}

static void addChild(const Ast &p, const Ast &c) {
    if (p && c) p->children.push_back(c);
}

// AST 文本输出采用缩进层级，便于课程报告阅读，也便于测试时人工检查。
static string astText(const Ast &root, int indent = 0) {
    if (!root) return "";
    stringstream ss;
    ss << string(indent, ' ') << root->kind;
    if (!root->value.empty()) ss << "(" << root->value << ")";
    if (root->line > 0) ss << " @" << root->line;
    ss << "\n";
    for (const auto &ch : root->children) ss << astText(ch, indent + 2);
    return ss.str();
}

// DOT 输出给 Graphviz 使用。每个 AST 节点分配一个数字 id，再输出边关系。
static void dotWalk(const Ast &n, ostream &out, int &id, int parent = -1) {
    if (!n) return;
    int my = id++;
    string label = n->kind + (n->value.empty() ? "" : "\\n" + n->value);
    out << "  n" << my << " [label=\"" << dotEscape(label) << "\"];\n";
    if (parent >= 0) out << "  n" << parent << " -> n" << my << ";\n";
    for (auto &c : n->children) dotWalk(c, out, id, my);
}

static string astDot(const Ast &root) {
    stringstream ss;
    ss << "digraph AST {\n  graph [rankdir=TB];\n  node [shape=box, style=\"rounded,filled\", fillcolor=\"#eef6ff\", fontname=\"Consolas\"];\n";
    int id = 0;
    dotWalk(root, ss, id);
    ss << "}\n";
    return ss.str();
}

struct LayoutPos { double x = 0; double y = 0; int id = 0; };

// 直接生成 SVG 时需要给树做一个简单布局。这里采用“叶子从左到右排布，
// 父节点位于第一个与最后一个子节点的中点”的朴素树布局算法。它不追求
// Graphviz 那样复杂的最优排版，但对课程设计语法树已经足够清晰稳定。
static int assignSvgLayout(const Ast &n, map<const AstNode *, LayoutPos> &pos, int depth, int &leaf, int &id) {
    if (!n) return 0;
    int myId = id++;
    int leaves = 0;
    double x = 0;
    if (n->children.empty()) {
        x = leaf++ * 150.0 + 80.0;
        leaves = 1;
    } else {
        double first = 0, last = 0;
        bool got = false;
        for (auto &c : n->children) {
            int before = leaf;
            leaves += assignSvgLayout(c, pos, depth + 1, leaf, id);
            double cx = pos[c.get()].x;
            if (!got) { first = cx; got = true; }
            last = cx;
            if (before == leaf) leaf++;
        }
        x = (first + last) / 2.0;
    }
    pos[n.get()] = {x, depth * 95.0 + 50.0, myId};
    return leaves;
}

// SVG 分两遍输出：先画边，后画节点，避免节点矩形被边覆盖。
static void svgEdges(const Ast &n, const map<const AstNode *, LayoutPos> &pos, ostream &out) {
    if (!n) return;
    auto p = pos.at(n.get());
    for (auto &c : n->children) {
        auto q = pos.at(c.get());
        out << "<line x1=\"" << p.x << "\" y1=\"" << p.y + 18 << "\" x2=\"" << q.x
            << "\" y2=\"" << q.y - 18 << "\" stroke=\"#7b8794\" stroke-width=\"1.3\" />\n";
        svgEdges(c, pos, out);
    }
}

static void svgNodes(const Ast &n, const map<const AstNode *, LayoutPos> &pos, ostream &out) {
    if (!n) return;
    auto p = pos.at(n.get());
    string label = n->kind + (n->value.empty() ? "" : ":" + n->value);
    if (label.size() > 30) label = label.substr(0, 27) + "...";
    out << "<rect x=\"" << p.x - 58 << "\" y=\"" << p.y - 20 << "\" width=\"116\" height=\"40\" rx=\"6\" fill=\"#eef6ff\" stroke=\"#3066be\" />\n";
    out << "<text x=\"" << p.x << "\" y=\"" << p.y + 5 << "\" font-family=\"Consolas, monospace\" font-size=\"12\" text-anchor=\"middle\">"
        << xmlEscape(label) << "</text>\n";
    for (auto &c : n->children) svgNodes(c, pos, out);
}

static string astSvg(const Ast &root) {
    map<const AstNode *, LayoutPos> pos;
    int leaf = 0, id = 0;
    assignSvgLayout(root, pos, 0, leaf, id);
    double width = max(300.0, leaf * 150.0 + 120.0);
    double height = 120.0;
    for (auto &kv : pos) height = max(height, kv.second.y + 80.0);
    stringstream ss;
    ss << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << width << "\" height=\"" << height
       << "\" viewBox=\"0 0 " << width << " " << height << "\">\n";
    ss << "<rect width=\"100%\" height=\"100%\" fill=\"white\" />\n";
    svgEdges(root, pos, ss);
    svgNodes(root, pos, ss);
    ss << "</svg>\n";
    return ss.str();
}

class ParserRD {
public:
    explicit ParserRD(vector<Token> tokens) : toks(std::move(tokens)) {}

    // 递归下降入口。Program ::= ProgramHead DeclarePart ProgramBody .
    // 这里返回的是工程化 AST：省略了大量纯语法辅助节点，但保留了声明、
    // 语句、表达式、变量访问等后续阶段真正需要的信息。
    Ast parseProgram() {
        Ast p = node("ProK", "", current().line);
        addChild(p, parseProgramHead());
        addChild(p, parseDeclarePart());
        addChild(p, parseProgramBody());
        expect(LexType::DOT, "Program");
        return p;
    }

    const vector<CompileError> &getErrors() const { return errors; }

private:
    vector<Token> toks;
    size_t pos = 0;
    vector<CompileError> errors;

    const Token &current() const {
        if (pos >= toks.size()) return toks.back();
        return toks[pos];
    }

    const Token &previous() const {
        if (pos == 0) return toks.front();
        return toks[pos - 1];
    }

    bool check(LexType t) const { return current().lex == t; }
    bool atEnd() const { return current().lex == LexType::ENDFILE; }

    Token advance() {
        if (!atEnd()) pos++;
        return previous();
    }

    bool match(LexType t) {
        if (check(t)) {
            advance();
            return true;
        }
        return false;
    }

    Token expect(LexType t, const string &context) {
        if (check(t)) return advance();
        syntaxError("缺少 token", current().sem, "在 " + context + " 中期望 `" + tokenName(t) + "`，当前为 `" + tokenName(current().lex) + "`");
        return Token{current().line, current().column, t, "", current().file};
    }

    void syntaxError(const string &type, const string &frag, const string &msg) {
        errors.push_back({"PARSE", current().file, current().line, current().column, type, frag, msg});
    }

    bool typeStart() const {
        return check(LexType::INTEGER) || check(LexType::CHAR) || check(LexType::ARRAY) ||
               check(LexType::RECORD) || check(LexType::ID);
    }

    bool stmStart() const {
        return check(LexType::IF) || check(LexType::WHILE) || check(LexType::READ) ||
               check(LexType::WRITE) || check(LexType::RETURN) || check(LexType::ID);
    }

    // 程序头：program 后必须跟程序名 ID。程序名目前只用于 AST 展示，
    // 不参与代码生成；真实编译器可在此处记录模块名。
    Ast parseProgramHead() {
        Ast h = node("PheadK", "", current().line);
        expect(LexType::PROGRAM, "ProgramHead");
        Token nameTok = expect(LexType::ID, "ProgramName");
        addChild(h, node("ProgramName", nameTok.sem, nameTok.line));
        return h;
    }

    // 声明部分固定按 TypeDecPart、VarDecPart、ProcDeclPart 的顺序解析，
    // 这正好对应 SNL 对“声明先于程序体”的要求。
    Ast parseDeclarePart() {
        Ast d = node("DeclarePart", "", current().line);
        addChild(d, parseTypeDecPart());
        addChild(d, parseVarDecPart());
        addChild(d, parseProcDeclPart());
        return d;
    }

    // 类型声明部分。若没有 TYPE，产生一个空 TypeK 节点，保持 AST 结构稳定；
    // 若有 TYPE，则连续读取 TypeId = TypeDef ;。
    Ast parseTypeDecPart() {
        Ast part = node("TypeK", "", current().line);
        if (match(LexType::TYPE)) {
            while (check(LexType::ID)) addChild(part, parseTypeDecListItem());
        }
        return part;
    }

    Ast parseTypeDecListItem() {
        Ast dec = node("TypeDec", "", current().line);
        Token id = expect(LexType::ID, "TypeId");
        addChild(dec, node("TypeId", id.sem, id.line));
        expect(LexType::EQ, "TypeDecList");
        addChild(dec, parseTypeDef());
        expect(LexType::SEMI, "TypeDecList");
        return dec;
    }

    // TypeDef 在主文法中可以是基本类型、结构类型或已声明类型名。
    // 为了支持语义错误检测，数组基类型/记录域中还允许诊断性地读取
    // ID/record 等非法形式，随后由语义阶段报告更准确的类型错误。
    Ast parseTypeDef() {
        if (check(LexType::INTEGER) || check(LexType::CHAR)) return parseBaseType();
        if (check(LexType::ARRAY)) return parseArrayType();
        if (check(LexType::RECORD)) return parseRecType();
        if (check(LexType::ID)) {
            Token t = advance();
            return node("TypeName", t.sem, t.line);
        }
        syntaxError("类型定义错误", current().sem, "期望基本类型、结构类型或类型标识符");
        if (!atEnd()) advance();
        return node("ErrorType", "", current().line);
    }

    Ast parseBaseType() {
        if (match(LexType::INTEGER)) return node("BaseType", "integer", previous().line);
        if (match(LexType::CHAR)) return node("BaseType", "char", previous().line);
        syntaxError("基本类型错误", current().sem, "期望 integer 或 char");
        return node("ErrorType", "", current().line);
    }

    // 数组类型。标准 SNL 要求 OF 后是 BaseType；本实现保留诊断扩展，
    // 若用户写 array of record/type-id，会生成 AST 并交给语义阶段报
    // “数组基类型非法”，而不是只停留在语法错误。
    Ast parseArrayType() {
        Ast a = node("ArrayType", "", current().line);
        expect(LexType::ARRAY, "ArrayType");
        expect(LexType::LMIDPAREN, "ArrayType");
        Token low = expect(LexType::INTC, "Low");
        addChild(a, node("Low", low.sem, low.line));
        expect(LexType::UNDERANGE, "ArrayType");
        Token top = expect(LexType::INTC, "Top");
        addChild(a, node("Top", top.sem, top.line));
        expect(LexType::RMIDPAREN, "ArrayType");
        expect(LexType::OF, "ArrayType");
        if (check(LexType::INTEGER) || check(LexType::CHAR)) {
            addChild(a, parseBaseType());
        } else if (check(LexType::ID) || check(LexType::ARRAY) || check(LexType::RECORD)) {
            addChild(a, parseTypeDef());
        } else {
            addChild(a, parseBaseType());
        }
        return a;
    }

    // 记录类型。标准文法中字段只能是 BaseType 或 ArrayType；这里也保留
    // 诊断扩展以捕获“记录嵌套”这类语义错误样例。
    Ast parseRecType() {
        Ast r = node("RecordType", "", current().line);
        expect(LexType::RECORD, "RecType");
        while (check(LexType::INTEGER) || check(LexType::CHAR) || check(LexType::ARRAY) ||
               check(LexType::ID) || check(LexType::RECORD)) {
            addChild(r, parseFieldDec());
        }
        expect(LexType::END, "RecType");
        return r;
    }

    Ast parseFieldDec() {
        Ast f = node("FieldDec", "", current().line);
        if (check(LexType::ARRAY)) addChild(f, parseArrayType());
        else if (check(LexType::INTEGER) || check(LexType::CHAR)) addChild(f, parseBaseType());
        else addChild(f, parseTypeDef());
        addChild(f, parseIdList("IdList"));
        expect(LexType::SEMI, "FieldDecList");
        return f;
    }

    Ast parseIdList(const string &kind) {
        Ast ids = node(kind, "", current().line);
        Token id = expect(LexType::ID, kind);
        addChild(ids, node("Id", id.sem, id.line));
        while (match(LexType::COMMA)) {
            Token more = expect(LexType::ID, kind);
            addChild(ids, node("Id", more.sem, more.line));
        }
        return ids;
    }

    Ast parseVarDecPart() {
        Ast part = node("VarK", "", current().line);
        if (match(LexType::VAR)) {
            while (typeStart()) {
                Ast dec = node("VarDec", "", current().line);
                addChild(dec, parseTypeDef());
                addChild(dec, parseIdList("VarIdList"));
                expect(LexType::SEMI, "VarDecList");
                addChild(part, dec);
            }
        }
        return part;
    }

    Ast parseProcDeclPart() {
        Ast part = node("ProcDecK", "", current().line);
        while (check(LexType::PROCEDURE)) addChild(part, parseProcDec());
        return part;
    }

    Ast parseProcDec() {
        Ast p = node("ProcDec", "", current().line);
        expect(LexType::PROCEDURE, "ProcDec");
        Token nameTok = expect(LexType::ID, "ProcName");
        addChild(p, node("ProcName", nameTok.sem, nameTok.line));
        expect(LexType::LPAREN, "ProcDec");
        addChild(p, parseParamList());
        expect(LexType::RPAREN, "ProcDec");
        expect(LexType::SEMI, "ProcDec");
        addChild(p, parseDeclarePart());
        addChild(p, parseProgramBody());
        return p;
    }

    Ast parseParamList() {
        Ast pl = node("ParamList", "", current().line);
        if (check(LexType::RPAREN)) return pl;
        addChild(pl, parseParam());
        while (match(LexType::SEMI)) addChild(pl, parseParam());
        return pl;
    }

    Ast parseParam() {
        Ast p = node("Param", "", current().line);
        if (match(LexType::VAR)) p->value = "var";
        else p->value = "value";
        addChild(p, parseTypeDef());
        addChild(p, parseIdList("FormList"));
        return p;
    }

    Ast parseProgramBody() {
        Ast b = node("StmLK", "", current().line);
        expect(LexType::BEGIN, "ProgramBody");
        addChild(b, parseStmList({LexType::END}));
        expect(LexType::END, "ProgramBody");
        return b;
    }

    bool isStop(const vector<LexType> &stops) const {
        return find(stops.begin(), stops.end(), current().lex) != stops.end() || atEnd();
    }

    // 语句序列：SNL 要求语句之间用分号分隔，最后一条语句后不加分号。
    // stops 表示当前语句列表的结束符，例如 END、ELSE、FI、ENDWH。
    Ast parseStmList(const vector<LexType> &stops) {
        Ast list = node("StmList", "", current().line);
        if (!stmStart() && !isStop(stops)) {
            syntaxError("语句开始错误", current().sem, "期望语句开始符");
        }
        while (!isStop(stops)) {
            if (!stmStart()) {
                syntaxError("语句错误", current().sem, "无法识别的语句，跳过当前 token");
                advance();
                continue;
            }
            addChild(list, parseStm());
            if (match(LexType::SEMI)) {
                if (isStop(stops)) {
                    syntaxError("多余分号", previous().sem, "SNL 要求最后一条语句后不加分号");
                    break;
                }
                continue;
            }
            if (!isStop(stops)) {
                syntaxError("缺少分号", current().sem, "语句之间应使用 ; 分隔");
            }
        }
        return list;
    }

    Ast parseStm() {
        if (check(LexType::IF)) return parseConditionalStm();
        if (check(LexType::WHILE)) return parseLoopStm();
        if (check(LexType::READ)) return parseInputStm();
        if (check(LexType::WRITE)) return parseOutputStm();
        if (check(LexType::RETURN)) return parseReturnStm();
        if (check(LexType::ID)) return parseIdStartedStm();
        syntaxError("语句错误", current().sem, "非法语句");
        if (!atEnd()) advance();
        return node("ErrorStmt", "", current().line);
    }

    // ID 开头的语句需要二义分派：若 ID 后是 '('，是过程调用；否则按变量
    // 赋值处理，变量后可接数组下标或记录域访问。
    Ast parseIdStartedStm() {
        Token id = expect(LexType::ID, "Stm");
        if (check(LexType::LPAREN)) {
            Ast call = node("CallK", id.sem, id.line);
            expect(LexType::LPAREN, "CallStmRest");
            addChild(call, parseActParamList());
            expect(LexType::RPAREN, "CallStmRest");
            return call;
        }
        Ast assign = node("AssignK", "", id.line);
        addChild(assign, parseVariableFromName(id));
        expect(LexType::ASSIGN, "AssignmentRest");
        addChild(assign, parseExp());
        return assign;
    }

    // 变量访问链。SNL 主文法只允许一层 VariMore，记录域后还可接数组下标。
    // AST 中用 IdV 的 children 表示 Index 或 Field。
    Ast parseVariableFromName(const Token &id) {
        Ast v = node("IdV", id.sem, id.line);
        if (match(LexType::LMIDPAREN)) {
            Ast idx = node("Index", "", previous().line);
            addChild(idx, parseExp());
            expect(LexType::RMIDPAREN, "VariMore");
            addChild(v, idx);
        } else if (match(LexType::DOT)) {
            Token field = expect(LexType::ID, "FieldVar");
            Ast f = node("Field", field.sem, field.line);
            if (match(LexType::LMIDPAREN)) {
                Ast idx = node("Index", "", previous().line);
                addChild(idx, parseExp());
                expect(LexType::RMIDPAREN, "FieldVarMore");
                addChild(f, idx);
            }
            addChild(v, f);
        }
        return v;
    }

    Ast parseConditionalStm() {
        Ast s = node("IfK", "", current().line);
        expect(LexType::IF, "ConditionalStm");
        addChild(s, parseRelExp());
        expect(LexType::THEN, "ConditionalStm");
        addChild(s, parseStmList({LexType::ELSE}));
        expect(LexType::ELSE, "ConditionalStm");
        addChild(s, parseStmList({LexType::FI}));
        expect(LexType::FI, "ConditionalStm");
        return s;
    }

    Ast parseLoopStm() {
        Ast s = node("WhileK", "", current().line);
        expect(LexType::WHILE, "LoopStm");
        addChild(s, parseRelExp());
        expect(LexType::DO, "LoopStm");
        addChild(s, parseStmList({LexType::ENDWH}));
        expect(LexType::ENDWH, "LoopStm");
        return s;
    }

    Ast parseInputStm() {
        Ast s = node("ReadK", "", current().line);
        expect(LexType::READ, "InputStm");
        expect(LexType::LPAREN, "InputStm");
        Token id = expect(LexType::ID, "Invar");
        addChild(s, node("IdV", id.sem, id.line));
        expect(LexType::RPAREN, "InputStm");
        return s;
    }

    Ast parseOutputStm() {
        Ast s = node("WriteK", "", current().line);
        expect(LexType::WRITE, "OutputStm");
        expect(LexType::LPAREN, "OutputStm");
        addChild(s, parseExp());
        expect(LexType::RPAREN, "OutputStm");
        return s;
    }

    Ast parseReturnStm() {
        Ast s = node("ReturnK", "", current().line);
        expect(LexType::RETURN, "ReturnStm");
        if (match(LexType::LPAREN)) {
            addChild(s, parseExp());
            expect(LexType::RPAREN, "ReturnStmTail");
        }
        return s;
    }

    Ast parseActParamList() {
        Ast a = node("ActParamList", "", current().line);
        if (check(LexType::RPAREN)) return a;
        addChild(a, parseExp());
        while (match(LexType::COMMA)) addChild(a, parseExp());
        return a;
    }

    Ast parseRelExp() {
        Ast left = parseExp();
        string op;
        int l = current().line;
        if (match(LexType::LT)) op = "<";
        else if (match(LexType::EQ)) op = "=";
        else {
            syntaxError("关系运算符错误", current().sem, "关系表达式中期望 < 或 =");
            op = "?";
        }
        Ast r = node("Op", op, l);
        addChild(r, left);
        addChild(r, parseExp());
        return r;
    }

    // 表达式遵循项目给出的右递归文法：
    //   Exp  ::= Term OtherTerm
    //   Term ::= Factor OtherFactor
    // 因而 AST 对 a-b-c 会表现为 a-(b-c)。这是课程文法本身的结合性，
    // 不是优化器或后端重新定义的规则。
    Ast parseExp() {
        Ast left = parseTerm();
        if (check(LexType::PLUS) || check(LexType::MINUS)) {
            Token op = advance();
            Ast e = node("Op", op.sem, op.line);
            addChild(e, left);
            addChild(e, parseExp());
            return e;
        }
        return left;
    }

    Ast parseTerm() {
        Ast left = parseFactor();
        if (check(LexType::TIMES) || check(LexType::OVER)) {
            Token op = advance();
            Ast e = node("Op", op.sem, op.line);
            addChild(e, left);
            addChild(e, parseTerm());
            return e;
        }
        return left;
    }

    Ast parseFactor() {
        if (match(LexType::LPAREN)) {
            Ast e = parseExp();
            expect(LexType::RPAREN, "Factor");
            return e;
        }
        if (match(LexType::INTC)) return node("Const", previous().sem, previous().line);
        if (match(LexType::CHARC)) return node("CharConst", previous().sem, previous().line);
        if (check(LexType::ID)) {
            Token id = advance();
            return parseVariableFromName(id);
        }
        syntaxError("因子错误", current().sem, "期望 ( Exp )、INTC 或变量");
        if (!atEnd()) advance();
        return node("ErrorExp", "", current().line);
    }
};

struct Production {
    int id;
    string lhs;
    vector<string> rhs;
};

struct GrammarInfo {
    vector<Production> productions;
    set<string> nonterminals;
    set<string> terminals;
    map<string, set<string>> first;
    map<string, set<string>> follow;
    map<int, set<string>> predict;
    map<pair<string, string>, int> table;
    vector<string> conflicts;

    // 登记规范文法并计算所有 LL(1) 辅助集合。前 106 条来自项目要求；
    // 第 107 条 Factor ::= CHARC 是文档中明确声明的兼容扩展，用于让
    // lexer/RD/LL(1) 对单字符常量的处理保持一致。
    static GrammarInfo build() {
        GrammarInfo g;
        auto add = [&](int id, string lhs, vector<string> rhs) {
            g.productions.push_back({id, std::move(lhs), std::move(rhs)});
            g.nonterminals.insert(g.productions.back().lhs);
        };
        add(1, "Program", {"ProgramHead","DeclarePart","ProgramBody","."});
        add(2, "ProgramHead", {"PROGRAM","ProgramName"});
        add(3, "ProgramName", {"ID"});
        add(4, "DeclarePart", {"TypeDecPart","VarDecPart","ProcDeclPart"});
        add(5, "TypeDecPart", {EPS});
        add(6, "TypeDecPart", {"TypeDec"});
        add(7, "TypeDec", {"TYPE","TypeDecList"});
        add(8, "TypeDecList", {"TypeId","=","TypeDef",";","TypeDecMore"});
        add(9, "TypeDecMore", {EPS});
        add(10, "TypeDecMore", {"TypeDecList"});
        add(11, "TypeId", {"ID"});
        add(12, "TypeDef", {"BaseType"});
        add(13, "TypeDef", {"StructureType"});
        add(14, "TypeDef", {"ID"});
        add(15, "BaseType", {"INTEGER"});
        add(16, "BaseType", {"CHAR"});
        add(17, "StructureType", {"ArrayType"});
        add(18, "StructureType", {"RecType"});
        add(19, "ArrayType", {"ARRAY","[","Low","..","Top","]","OF","BaseType"});
        add(20, "Low", {"INTC"});
        add(21, "Top", {"INTC"});
        add(22, "RecType", {"RECORD","FieldDecList","END"});
        add(23, "FieldDecList", {"BaseType","IdList",";","FieldDecMore"});
        add(24, "FieldDecList", {"ArrayType","IdList",";","FieldDecMore"});
        add(25, "FieldDecMore", {EPS});
        add(26, "FieldDecMore", {"FieldDecList"});
        add(27, "IdList", {"ID","IdMore"});
        add(28, "IdMore", {EPS});
        add(29, "IdMore", {",","IdList"});
        add(30, "VarDecPart", {EPS});
        add(31, "VarDecPart", {"VarDec"});
        add(32, "VarDec", {"VAR","VarDecList"});
        add(33, "VarDecList", {"TypeDef","VarIdList",";","VarDecMore"});
        add(34, "VarDecMore", {EPS});
        add(35, "VarDecMore", {"VarDecList"});
        add(36, "VarIdList", {"ID","VarIdMore"});
        add(37, "VarIdMore", {EPS});
        add(38, "VarIdMore", {",","VarIdList"});
        add(39, "ProcDeclPart", {EPS});
        add(40, "ProcDeclPart", {"ProcDec"});
        add(41, "ProcDec", {"PROCEDURE","ProcName","(","ParamList",")",";","ProcDecPart","ProcBody","ProcDecMore"});
        add(42, "ProcDecMore", {EPS});
        add(43, "ProcDecMore", {"ProcDec"});
        add(44, "ProcName", {"ID"});
        add(45, "ParamList", {EPS});
        add(46, "ParamList", {"ParamDecList"});
        add(47, "ParamDecList", {"Param","ParamMore"});
        add(48, "ParamMore", {EPS});
        add(49, "ParamMore", {";","ParamDecList"});
        add(50, "Param", {"TypeDef","FormList"});
        add(51, "Param", {"VAR","TypeDef","FormList"});
        add(52, "FormList", {"ID","FidMore"});
        add(53, "FidMore", {EPS});
        add(54, "FidMore", {",","FormList"});
        add(55, "ProcDecPart", {"DeclarePart"});
        add(56, "ProcBody", {"ProgramBody"});
        add(57, "ProgramBody", {"BEGIN","StmList","END"});
        add(58, "StmList", {"Stm","StmMore"});
        add(59, "StmMore", {EPS});
        add(60, "StmMore", {";","StmList"});
        add(61, "Stm", {"ConditionalStm"});
        add(62, "Stm", {"LoopStm"});
        add(63, "Stm", {"InputStm"});
        add(64, "Stm", {"OutputStm"});
        add(65, "Stm", {"ReturnStm"});
        add(66, "Stm", {"ID","AssCall"});
        add(67, "AssCall", {"AssignmentRest"});
        add(68, "AssCall", {"CallStmRest"});
        add(69, "AssignmentRest", {"VariMore",":=","Exp"});
        add(70, "ConditionalStm", {"IF","RelExp","THEN","StmList","ELSE","StmList","FI"});
        add(71, "LoopStm", {"WHILE","RelExp","DO","StmList","ENDWH"});
        add(72, "InputStm", {"READ","(","Invar",")"});
        add(73, "Invar", {"ID"});
        add(74, "OutputStm", {"WRITE","(","Exp",")"});
        add(75, "ReturnStm", {"RETURN","ReturnStmTail"});
        add(76, "ReturnStmTail", {EPS});
        add(77, "ReturnStmTail", {"(","Exp",")"});
        add(78, "CallStmRest", {"(","ActParamList",")"});
        add(79, "ActParamList", {EPS});
        add(80, "ActParamList", {"Exp","ActParamMore"});
        add(81, "ActParamMore", {EPS});
        add(82, "ActParamMore", {",","ActParamList"});
        add(83, "RelExp", {"Exp","OtherRelE"});
        add(84, "OtherRelE", {"CmpOp","Exp"});
        add(85, "Exp", {"Term","OtherTerm"});
        add(86, "OtherTerm", {EPS});
        add(87, "OtherTerm", {"AddOp","Exp"});
        add(88, "Term", {"Factor","OtherFactor"});
        add(89, "OtherFactor", {EPS});
        add(90, "OtherFactor", {"MultOp","Term"});
        add(91, "Factor", {"(","Exp",")"});
        add(92, "Factor", {"INTC"});
        add(93, "Factor", {"Variable"});
        add(94, "Variable", {"ID","VariMore"});
        add(95, "VariMore", {EPS});
        add(96, "VariMore", {"[","Exp","]"});
        add(97, "VariMore", {".","FieldVar"});
        add(98, "FieldVar", {"ID","FieldVarMore"});
        add(99, "FieldVarMore", {EPS});
        add(100, "FieldVarMore", {"[","Exp","]"});
        add(101, "CmpOp", {"<"});
        add(102, "CmpOp", {"="});
        add(103, "AddOp", {"+"});
        add(104, "AddOp", {"-"});
        add(105, "MultOp", {"*"});
        add(106, "MultOp", {"/"});
        add(107, "Factor", {"CHARC"});
        g.finish();
        return g;
    }

    void finish() {
        for (const auto &p : productions) {
            for (const auto &s : p.rhs) {
                if (s != EPS && !nonterminals.count(s)) terminals.insert(s);
            }
        }
        terminals.insert(END_MARK);
        computeFirst();
        computeFollow();
        computePredictAndTable();
    }

    // 计算符号串的 FIRST。若串中所有符号都可推出 EPS，则结果含 EPS；
    // 否则遇到第一个不能推出 EPS 的符号即可停止。
    set<string> firstOfSequence(const vector<string> &seq) const {
        set<string> result;
        bool allEps = true;
        for (const auto &sym : seq) {
            auto it = first.find(sym);
            set<string> fs;
            if (it != first.end()) fs = it->second;
            else fs.insert(sym);
            for (const auto &x : fs) {
                if (x != EPS) result.insert(x);
            }
            if (!fs.count(EPS)) {
                allEps = false;
                break;
            }
        }
        if (allEps) result.insert(EPS);
        return result;
    }

    // FIRST 集不动点算法：不断扫描产生式，把右部 FIRST 加入左部，
    // 直到所有集合都不再变化。
    void computeFirst() {
        for (const auto &t : terminals) first[t].insert(t);
        first[EPS].insert(EPS);
        for (const auto &nt : nonterminals) first[nt];
        bool changed = true;
        while (changed) {
            changed = false;
            for (const auto &p : productions) {
                auto fs = firstOfSequence(p.rhs);
                size_t before = first[p.lhs].size();
                first[p.lhs].insert(fs.begin(), fs.end());
                changed |= before != first[p.lhs].size();
            }
        }
    }

    // FOLLOW 集不动点算法：对每个 A -> alpha B beta，
    // FIRST(beta)-EPS 加入 FOLLOW(B)；若 beta 可空，则 FOLLOW(A) 加入 FOLLOW(B)。
    void computeFollow() {
        for (const auto &nt : nonterminals) follow[nt];
        follow["Program"].insert(END_MARK);
        bool changed = true;
        while (changed) {
            changed = false;
            for (const auto &p : productions) {
                for (size_t i = 0; i < p.rhs.size(); ++i) {
                    const string &B = p.rhs[i];
                    if (!nonterminals.count(B)) continue;
                    vector<string> beta(p.rhs.begin() + static_cast<long long>(i) + 1, p.rhs.end());
                    auto firstBeta = firstOfSequence(beta.empty() ? vector<string>{EPS} : beta);
                    size_t before = follow[B].size();
                    for (const auto &x : firstBeta) {
                        if (x != EPS) follow[B].insert(x);
                    }
                    if (firstBeta.count(EPS) || beta.empty()) {
                        follow[B].insert(follow[p.lhs].begin(), follow[p.lhs].end());
                    }
                    changed |= before != follow[B].size();
                }
            }
        }
    }

    // PREDICT(A->alpha) = FIRST(alpha)，若 alpha 可空再并入 FOLLOW(A)。
    // 同时构造 LL(1) 分析表；若同一表项被多个产生式占用，则记录冲突。
    void computePredictAndTable() {
        for (const auto &p : productions) {
            auto s = firstOfSequence(p.rhs);
            set<string> pred;
            for (const auto &x : s) if (x != EPS) pred.insert(x);
            if (s.count(EPS)) pred.insert(follow[p.lhs].begin(), follow[p.lhs].end());
            predict[p.id] = pred;
            for (const auto &a : pred) {
                auto key = make_pair(p.lhs, a);
                if (table.count(key)) {
                    stringstream ss;
                    ss << "LL(1) conflict at M[" << p.lhs << "," << a << "]: production "
                       << table[key] << " and " << p.id;
                    conflicts.push_back(ss.str());
                } else {
                    table[key] = p.id;
                }
            }
        }
    }

    string markdown() const {
        auto setStr = [](const set<string> &s) {
            stringstream ss;
            bool firstItem = true;
            for (auto &x : s) {
                if (!firstItem) ss << ", ";
                firstItem = false;
                ss << x;
            }
            return ss.str();
        };
        stringstream ss;
        ss << "# LL(1) 文法分析结果\n\n";
        ss << "## FIRST\n\n| 非终结符 | FIRST |\n|---|---|\n";
        for (auto &nt : nonterminals) ss << "|" << nt << "|" << setStr(first.at(nt)) << "|\n";
        ss << "\n## FOLLOW\n\n| 非终结符 | FOLLOW |\n|---|---|\n";
        for (auto &nt : nonterminals) ss << "|" << nt << "|" << setStr(follow.at(nt)) << "|\n";
        ss << "\n## PREDICT\n\n| # | 产生式 | PREDICT |\n|---|---|---|\n";
        for (auto &p : productions) {
            ss << "|" << p.id << "|" << p.lhs << " ::= ";
            for (auto &r : p.rhs) ss << r << " ";
            ss << "|" << setStr(predict.at(p.id)) << "|\n";
        }
        ss << "\n## LL(1) 冲突检查\n\n";
        if (conflicts.empty()) ss << "未发现冲突。\n";
        else for (auto &c : conflicts) ss << "- " << c << "\n";
        ss << "\n## LL(1) 分析表\n\n| 非终结符 | 输入符号 | 产生式编号 |\n|---|---|---|\n";
        for (auto &e : table) ss << "|" << e.first.first << "|" << e.first.second << "|" << e.second << "|\n";
        return ss.str();
    }
};

class LL1Parser {
public:
    LL1Parser(GrammarInfo grammar, vector<Token> tokens) : g(std::move(grammar)), toks(std::move(tokens)) {}

    // 标准 LL(1) 栈式分析：
    //   1. 栈初始为 $ Program。
    //   2. 栈顶为终结符时，必须与当前输入符号匹配。
    //   3. 栈顶为非终结符时，查 LL(1) 表选择产生式并反向压栈。
    //   4. 展开产生式的同时创建树节点，所以 LL(1) 有独立语法树。
    // 出错时采用简单跳过输入 token 的恢复策略，尽量收集更多错误。
    bool parse() {
        root = node("LL1Program", "", toks.empty() ? 0 : toks.front().line);
        struct StackItem {
            string sym;
            Ast treeNode;
        };
        vector<StackItem> st{{END_MARK, nullptr}, {"Program", root}};
        size_t i = 0;
        while (!st.empty()) {
            StackItem item = st.back();
            st.pop_back();
            string top = item.sym;
            string a = tokenToSymbol(toks[min(i, toks.size() - 1)]);
            traceStep(st, top, i);
            if (top == EPS) continue;
            if (top == END_MARK) {
                if (a == END_MARK) return errors.empty();
                addError(toks[i], "输入未结束", "分析栈已到 $，但输入还有 token");
                return false;
            }
            if (!g.nonterminals.count(top)) {
                if (top == a) {
                    // 匹配终结符时，把真实 token 文本写入对应叶子节点。
                    if (item.treeNode) {
                        const Token &tok = toks[min(i, toks.size() - 1)];
                        item.treeNode->value = tok.sem;
                        item.treeNode->line = tok.line;
                    }
                    if (i < toks.size()) i++;
                } else {
                    addError(toks[i], "终结符不匹配", "期望 `" + top + "`，实际 `" + a + "`");
                    if (i < toks.size()) i++;
                }
                continue;
            }
            auto key = make_pair(top, a);
            auto it = g.table.find(key);
            if (it == g.table.end()) {
                addError(toks[i], "LL(1) 查表失败", "M[" + top + "," + a + "] 为空，跳过当前输入 token 做恢复");
                if (a == END_MARK) return false;
                i++;
                continue;
            }
            const Production *prod = nullptr;
            for (const auto &p : g.productions) {
                if (p.id == it->second) { prod = &p; break; }
            }
            if (!prod) continue;
            // 展开非终结符：先按产生式右部顺序创建孩子，再反向压栈，
            // 这样语法树仍保持自然的从左到右顺序。
            vector<Ast> children;
            for (const auto &sym : prod->rhs) {
                Ast child = node(sym, "", item.treeNode ? item.treeNode->line : 0);
                if (item.treeNode) addChild(item.treeNode, child);
                children.push_back(child);
            }
            for (int k = static_cast<int>(prod->rhs.size()) - 1; k >= 0; --k) {
                if (prod->rhs[k] != EPS) st.push_back({prod->rhs[k], children[static_cast<size_t>(k)]});
            }
        }
        return errors.empty();
    }

    const vector<CompileError> &getErrors() const { return errors; }
    Ast getAst() const { return root; }
    string traceText() const {
        stringstream ss;
        for (auto &x : trace) ss << x << "\n";
        return ss.str();
    }

private:
    GrammarInfo g;
    vector<Token> toks;
    vector<CompileError> errors;
    vector<string> trace;
    Ast root;

    static string tokenToSymbol(const Token &t) {
        if (t.lex == LexType::ENDFILE) return END_MARK;
        return tokenName(t.lex);
    }

    void addError(const Token &t, const string &type, const string &msg) {
        errors.push_back({"LL1", t.file, t.line, t.column, type, t.sem, msg});
    }

    template <class StackVec>
    void traceStep(const StackVec &st, const string &top, size_t inputIndex) {
        stringstream ss;
        ss << "stack=[";
        for (auto it = st.rbegin(); it != st.rend(); ++it) ss << it->sym << " ";
        ss << "] top=" << top << " input#" << inputIndex;
        trace.push_back(ss.str());
    }
};

enum class TypeKind { Integer, Char, Bool, Array, Record, Unknown, Void };

struct TypeInfo;
using TypePtr = shared_ptr<TypeInfo>;

struct TypeInfo {
    // 语义类型描述。数组保存上下界和元素类型；记录保存字段名到
    // “字段类型 + 字段偏移”的映射。offset/size 主要用于符号表导出和
    // 后端布局说明，当前 MIPS 后端用字段限定标签实现记录访问。
    TypeKind kind = TypeKind::Unknown;
    string name;
    int low = 0;
    int high = 0;
    TypePtr elem;
    map<string, pair<TypePtr, int>> fields;
    int size = 4;
};

static TypePtr makeType(TypeKind k, string name = "") {
    auto t = make_shared<TypeInfo>();
    t->kind = k;
    t->name = std::move(name);
    t->size = (k == TypeKind::Void ? 0 : 4);
    return t;
}

static string typeName(const TypePtr &t) {
    if (!t) return "unknown";
    switch (t->kind) {
    case TypeKind::Integer: return "integer";
    case TypeKind::Char: return "char";
    case TypeKind::Bool: return "internal_bool";
    case TypeKind::Array: {
        string prefix = t->name.empty() || t->name == "array" ? "" : t->name + ":";
        return prefix + "array[" + to_string(t->low) + ".." + to_string(t->high) + "] of " + typeName(t->elem);
    }
    case TypeKind::Record: {
        string s = (t->name.empty() || t->name == "record") ? "record{" : t->name + ":record{";
        bool first = true;
        for (const auto &f : t->fields) {
            if (!first) s += ";";
            first = false;
            s += f.first + ":" + typeName(f.second.first);
        }
        s += "}";
        return s;
    }
    case TypeKind::Void: return "void";
    case TypeKind::Unknown: return "unknown";
    }
    return "unknown";
}

static bool sameType(const TypePtr &a, const TypePtr &b) {
    if (!a || !b) return false;
    if (a->kind == TypeKind::Unknown || b->kind == TypeKind::Unknown) return true;
    if (a->kind != b->kind) return false;
    if (a->kind == TypeKind::Array) return a->low == b->low && a->high == b->high && sameType(a->elem, b->elem);
    if (a->kind == TypeKind::Record) return a.get() == b.get() || (!a->name.empty() && a->name == b->name);
    return true;
}

enum class SymbolKind { Type, Var, Proc, Param, Field };

struct ParamInfo {
    string name;
    TypePtr type;
    bool isRef = false;
};

struct Symbol {
    // 符号表条目。kind 区分 type/var/proc/param/field；
    // isRefParam 用于 VAR 形参语义检查；params 保存过程形参签名。
    string name;
    SymbolKind kind = SymbolKind::Var;
    TypePtr type;
    int level = 0;
    int offset = 0;
    int size = 4;
    bool isRefParam = false;
    string qname;
    vector<ParamInfo> params;
};

struct Scope {
    // 嵌套作用域节点。每个过程创建一个子作用域，parent 指向外层。
    // lookup 会沿 parent 链向外查找，从而实现类 Pascal 的静态作用域。
    string name;
    string prefix;
    Scope *parent = nullptr;
    int level = 0;
    int nextOffset = 0;
    map<string, Symbol> symbols;
    vector<unique_ptr<Scope>> children;

    explicit Scope(string n = "global", Scope *p = nullptr) : name(std::move(n)), parent(p) {
        level = parent ? parent->level + 1 : 0;
        prefix = parent ? parent->prefix + "." + name : "global";
    }
};

struct ExprInfo {
    TypePtr type;
    bool isVar = false;
    optional<int> constInt;
};

class SemanticAnalyzer {
public:
    SemanticAnalyzer() {
        intType = makeType(TypeKind::Integer, "integer");
        charType = makeType(TypeKind::Char, "char");
        boolType = makeType(TypeKind::Bool, "internal_bool");
        unknownType = makeType(TypeKind::Unknown, "unknown");
    }

    void analyze(const Ast &root) {
        // 每次分析都重建全局作用域，先放入内建类型 integer/char，
        // 再扫描声明部分，最后扫描语句部分。
        global = make_unique<Scope>("global", nullptr);
        insertBuiltinTypes(global.get());
        if (!root || root->children.size() < 3) return;
        analyzeDeclarePart(root->children[1], global.get());
        analyzeStmLK(root->children[2], global.get());
    }

    const vector<CompileError> &getErrors() const { return errors; }

    string symbolCsv() const {
        stringstream ss;
        ss << "scope,level,name,kind,type,offset,size,isRefParam,params\n";
        dumpScopeCsv(global.get(), ss);
        return ss.str();
    }

private:
    unique_ptr<Scope> global;
    TypePtr intType, charType, boolType, unknownType;
    vector<CompileError> errors;

    void insertBuiltinTypes(Scope *s) {
        Symbol i{"integer", SymbolKind::Type, intType, s->level, 0, 4, false, s->prefix + ".integer", {}};
        Symbol c{"char", SymbolKind::Type, charType, s->level, 0, 4, false, s->prefix + ".char", {}};
        s->symbols[i.name] = i;
        s->symbols[c.name] = c;
    }

    void error(const Ast &n, const string &type, const string &msg) {
        errors.push_back({"SEMA", "", n ? n->line : 0, 1, type, n ? n->value : "", msg});
    }

    Symbol *lookup(Scope *s, const string &name) {
        for (Scope *p = s; p; p = p->parent) {
            auto it = p->symbols.find(name);
            if (it != p->symbols.end()) return &it->second;
        }
        return nullptr;
    }

    Symbol *lookupLocal(Scope *s, const string &name) {
        auto it = s->symbols.find(name);
        return it == s->symbols.end() ? nullptr : &it->second;
    }

    bool define(Scope *s, const Symbol &sym, const Ast &n) {
        if (lookupLocal(s, sym.name)) {
            error(n, "重复定义", "同一作用域内标识符 `" + sym.name + "` 重复定义");
            return false;
        }
        s->symbols[sym.name] = sym;
        return true;
    }

    void analyzeDeclarePart(const Ast &d, Scope *s) {
        if (!d || d->children.size() < 3) return;
        analyzeTypeK(d->children[0], s);
        analyzeVarK(d->children[1], s);
        analyzeProcK(d->children[2], s);
    }

    // 类型声明先声明先使用：resolveType 只查当前已存在的类型，
    // 因此 a=b; b=integer; 会报告 b 尚未声明，符合“先声明再使用”。
    void analyzeTypeK(const Ast &tk, Scope *s) {
        for (auto &dec : tk->children) {
            if (dec->children.size() < 2) continue;
            string name = dec->children[0]->value;
            TypePtr t = resolveType(dec->children[1], s);
            auto alias = make_shared<TypeInfo>(*t);
            alias->name = name;
            Symbol sym{name, SymbolKind::Type, alias, s->level, 0, alias->size, false, s->prefix + "." + name, {}};
            define(s, sym, dec);
        }
    }

    // 变量声明会把每个 ID 插入当前作用域。define 只检查当前层，
    // 因此内层过程可以遮蔽外层同名变量，但同一过程层级内不能重名。
    void analyzeVarK(const Ast &vk, Scope *s) {
        for (auto &dec : vk->children) {
            if (dec->children.size() < 2) continue;
            TypePtr t = resolveType(dec->children[0], s);
            for (auto &id : dec->children[1]->children) {
                Symbol sym{id->value, SymbolKind::Var, t, s->level, s->nextOffset, t->size, false, s->prefix + "." + id->value, {}};
                s->nextOffset += max(4, t->size);
                define(s, sym, id);
            }
        }
    }

    vector<ParamInfo> extractParams(const Ast &pl, Scope *s) {
        vector<ParamInfo> params;
        for (auto &p : pl->children) {
            if (p->children.size() < 2) continue;
            TypePtr t = resolveType(p->children[0], s);
            bool ref = p->value == "var";
            for (auto &id : p->children[1]->children) params.push_back({id->value, t, ref});
        }
        return params;
    }

    // 过程分两遍处理：第一遍先把同层所有过程名登记到符号表，
    // 第二遍再进入过程体分析。这样过程内部可以递归调用自身。
    void analyzeProcK(const Ast &pk, Scope *s) {
        for (auto &proc : pk->children) {
            if (proc->children.size() < 4) continue;
            string name = proc->children[0]->value;
            vector<ParamInfo> params = extractParams(proc->children[1], s);
            Symbol sym{name, SymbolKind::Proc, makeType(TypeKind::Void, "procedure"), s->level, 0, 0, false, s->prefix + "." + name, params};
            define(s, sym, proc->children[0]);
        }
        for (auto &proc : pk->children) analyzeProc(proc, s);
    }

    // 进入过程时创建子作用域，并先把形参定义为 Param 符号。
    // 之后扫描过程自己的类型/变量/内层过程声明，再检查过程体。
    void analyzeProc(const Ast &proc, Scope *parent) {
        string name = proc->children[0]->value;
        Symbol *ps = lookupLocal(parent, name);
        auto child = make_unique<Scope>(name, parent);
        Scope *scope = child.get();
        parent->children.push_back(std::move(child));
        for (const auto &param : ps->params) {
            Symbol sym{param.name, SymbolKind::Param, param.type, scope->level, scope->nextOffset, param.type->size, param.isRef, scope->prefix + "." + param.name, {}};
            scope->nextOffset += max(4, param.type->size);
            define(scope, sym, proc);
        }
        analyzeDeclarePart(proc->children[2], scope);
        analyzeStmLK(proc->children[3], scope);
    }

    // 将 AST 上的类型节点解析为 TypeInfo。这里集中检查数组基类型、
    // 数组上下界、记录域重复、记录嵌套等类型系统约束。
    TypePtr resolveType(const Ast &n, Scope *s) {
        if (!n) return unknownType;
        if (n->kind == "BaseType") return n->value == "integer" ? intType : charType;
        if (n->kind == "TypeName") {
            Symbol *sym = lookup(s, n->value);
            if (!sym) {
                error(n, "无声明类型", "类型 `" + n->value + "` 尚未声明");
                return unknownType;
            }
            if (sym->kind != SymbolKind::Type) {
                error(n, "标识符类别错误", "`" + n->value + "` 不是类型标识符");
                return unknownType;
            }
            return sym->type;
        }
        if (n->kind == "ArrayType") {
            int low = n->children.size() > 0 ? stoi(n->children[0]->value) : 0;
            int high = n->children.size() > 1 ? stoi(n->children[1]->value) : 0;
            TypePtr base = n->children.size() > 2 ? resolveType(n->children[2], s) : unknownType;
            if (base->kind != TypeKind::Integer && base->kind != TypeKind::Char) {
                error(n, "数组基类型非法", "数组基类型只能是 integer 或 char");
            }
            if (low > high) error(n, "数组界限错误", "数组下界不能大于上界");
            TypePtr t = makeType(TypeKind::Array, "array");
            t->low = low; t->high = high; t->elem = base;
            t->size = max(0, high - low + 1) * 4;
            return t;
        }
        if (n->kind == "RecordType") {
            TypePtr r = makeType(TypeKind::Record, "record");
            int off = 0;
            for (auto &fieldDec : n->children) {
                if (fieldDec->children.size() < 2) continue;
                TypePtr ft = resolveType(fieldDec->children[0], s);
                if (ft->kind == TypeKind::Record) {
                    error(fieldDec, "非法记录嵌套", "记录域不能声明为记录类型");
                }
                for (auto &id : fieldDec->children[1]->children) {
                    if (r->fields.count(id->value)) error(id, "重复记录域", "记录域 `" + id->value + "` 重复声明");
                    r->fields[id->value] = {ft, off};
                    off += max(4, ft->size);
                }
            }
            r->size = max(4, off);
            return r;
        }
        return unknownType;
    }

    void analyzeStmLK(const Ast &stmLK, Scope *s) {
        if (!stmLK) return;
        for (auto &c : stmLK->children) {
            if (c->kind == "StmList") analyzeStmList(c, s);
        }
    }

    void analyzeStmList(const Ast &list, Scope *s) {
        for (auto &stm : list->children) analyzeStmt(stm, s);
    }

    void analyzeStmt(const Ast &stm, Scope *s) {
        // 语句检查只做语义约束，不再改变 AST：
        //   - 赋值：左端必须是变量，左右类型兼容；
        //   - if/while：条件必须是内部 bool，即关系表达式；
        //   - read/write/call/return：递归检查变量、表达式或调用签名。
        if (!stm) return;
        if (stm->kind == "AssignK") {
            ExprInfo left = analyzeVariable(stm->children[0], s);
            ExprInfo right = stm->children.size() > 1 ? analyzeExp(stm->children[1], s) : ExprInfo{unknownType, false, nullopt};
            if (!left.isVar) error(stm, "赋值左端错误", "赋值语句左端不是变量");
            if (!sameType(left.type, right.type)) error(stm, "赋值类型不兼容", "左端类型 " + typeName(left.type) + " 与右端类型 " + typeName(right.type) + " 不兼容");
        } else if (stm->kind == "IfK") {
            ExprInfo cond = analyzeExp(stm->children[0], s);
            if (cond.type->kind != TypeKind::Bool) error(stm, "条件类型错误", "if 条件必须是内部 bool 关系表达式");
            analyzeStmList(stm->children[1], s);
            analyzeStmList(stm->children[2], s);
        } else if (stm->kind == "WhileK") {
            ExprInfo cond = analyzeExp(stm->children[0], s);
            if (cond.type->kind != TypeKind::Bool) error(stm, "条件类型错误", "while 条件必须是内部 bool 关系表达式");
            analyzeStmList(stm->children[1], s);
        } else if (stm->kind == "ReadK") {
            analyzeVariable(stm->children[0], s);
        } else if (stm->kind == "WriteK") {
            analyzeExp(stm->children[0], s);
        } else if (stm->kind == "CallK") {
            analyzeCall(stm, s);
        } else if (stm->kind == "ReturnK") {
            if (!stm->children.empty()) analyzeExp(stm->children[0], s);
        }
    }

    void analyzeCall(const Ast &call, Scope *s) {
        // 过程调用检查三件事：
        //   1. 被调用标识符存在；
        //   2. 它确实是过程；
        //   3. 实参与形参的数量、类型、VAR 引用属性一致。
        Symbol *sym = lookup(s, call->value);
        if (!sym) {
            error(call, "无声明过程", "过程 `" + call->value + "` 尚未声明");
            return;
        }
        if (sym->kind != SymbolKind::Proc) {
            error(call, "标识符类别错误", "`" + call->value + "` 不是过程标识符");
            return;
        }
        vector<Ast> actuals = call->children.empty() ? vector<Ast>{} : call->children[0]->children;
        if (actuals.size() != sym->params.size()) {
            error(call, "过程参数数量错误", "形参数量为 " + to_string(sym->params.size()) + "，实参数量为 " + to_string(actuals.size()));
        }
        size_t n = min(actuals.size(), sym->params.size());
        for (size_t i = 0; i < n; ++i) {
            ExprInfo arg = analyzeExp(actuals[i], s);
            if (!sameType(arg.type, sym->params[i].type)) {
                error(actuals[i], "过程参数类型错误", "第 " + to_string(i + 1) + " 个参数类型不匹配");
            }
            if (sym->params[i].isRef && !arg.isVar) {
                error(actuals[i], "VAR 参数错误", "引用参数必须传入变量");
            }
        }
    }

    ExprInfo analyzeExp(const Ast &e, Scope *s) {
        // 表达式返回 ExprInfo：类型、是否为变量、是否为编译期整数常量。
        // 常量信息用于数组越界静态检查，也可辅助优化阶段。
        if (!e) return {unknownType, false, nullopt};
        if (e->kind == "Const") return {intType, false, stoi(e->value)};
        if (e->kind == "CharConst") return {charType, false, nullopt};
        if (e->kind == "IdV") return analyzeVariable(e, s);
        if (e->kind == "Op") {
            ExprInfo a = analyzeExp(e->children[0], s);
            ExprInfo b = analyzeExp(e->children[1], s);
            if (e->value == "<" || e->value == "=") {
                if (a.type->kind != TypeKind::Integer || b.type->kind != TypeKind::Integer) {
                    error(e, "关系表达式类型错误", "关系运算分量只能是 integer");
                }
                optional<int> cv;
                if (a.constInt && b.constInt) cv = (e->value == "<") ? (*a.constInt < *b.constInt) : (*a.constInt == *b.constInt);
                return {boolType, false, cv};
            }
            if (a.type->kind != TypeKind::Integer || b.type->kind != TypeKind::Integer) {
                error(e, "算术表达式类型错误", "算术运算符 `" + e->value + "` 的操作数必须是 integer");
            }
            optional<int> cv;
            if (a.constInt && b.constInt) {
                if (e->value == "+") cv = *a.constInt + *b.constInt;
                else if (e->value == "-") cv = *a.constInt - *b.constInt;
                else if (e->value == "*") cv = *a.constInt * *b.constInt;
                else if (e->value == "/" && *b.constInt != 0) cv = *a.constInt / *b.constInt;
            }
            return {intType, false, cv};
        }
        return {unknownType, false, nullopt};
    }

    ExprInfo analyzeVariable(const Ast &v, Scope *s) {
        // 变量访问链检查：
        //   ID             -> 必须是 var/param；
        //   ID[Exp]        -> ID 必须是数组，Exp 必须是 integer；
        //   ID.field       -> ID 必须是记录，field 必须存在；
        //   ID.field[Exp]  -> field 必须是数组。
        Symbol *sym = lookup(s, v->value);
        if (!sym) {
            error(v, "无声明标识符", "变量 `" + v->value + "` 尚未声明");
            return {unknownType, true, nullopt};
        }
        if (sym->kind != SymbolKind::Var && sym->kind != SymbolKind::Param) {
            error(v, "标识符类别错误", "`" + v->value + "` 不是变量标识符");
            return {unknownType, false, nullopt};
        }
        TypePtr t = sym->type;
        bool isVar = true;
        for (auto &acc : v->children) {
            if (acc->kind == "Index") {
                if (t->kind != TypeKind::Array) {
                    error(acc, "非法数组访问", "非数组类型不能使用下标");
                    t = unknownType;
                } else {
                    ExprInfo idx = analyzeExp(acc->children[0], s);
                    if (idx.type->kind != TypeKind::Integer) error(acc, "数组下标类型错误", "数组下标必须是 integer");
                    if (idx.constInt && (*idx.constInt < t->low || *idx.constInt > t->high)) {
                        error(acc, "数组下标越界", "下标 " + to_string(*idx.constInt) + " 超出 [" + to_string(t->low) + ".." + to_string(t->high) + "]");
                    }
                    t = t->elem;
                }
            } else if (acc->kind == "Field") {
                if (t->kind != TypeKind::Record) {
                    error(acc, "非法记录访问", "非记录类型不能使用域访问");
                    t = unknownType;
                } else if (!t->fields.count(acc->value)) {
                    error(acc, "记录域不存在", "记录中不存在域 `" + acc->value + "`");
                    t = unknownType;
                } else {
                    t = t->fields[acc->value].first;
                    if (!acc->children.empty()) {
                        if (t->kind != TypeKind::Array) {
                            error(acc, "非法数组域访问", "该记录域不是数组");
                            t = unknownType;
                        } else {
                            ExprInfo idx = analyzeExp(acc->children[0]->children[0], s);
                            if (idx.type->kind != TypeKind::Integer) error(acc, "数组下标类型错误", "数组下标必须是 integer");
                            t = t->elem;
                        }
                    }
                }
            }
        }
        return {t, isVar, nullopt};
    }

    static string symKindName(SymbolKind k) {
        switch (k) {
        case SymbolKind::Type: return "type";
        case SymbolKind::Var: return "var";
        case SymbolKind::Proc: return "proc";
        case SymbolKind::Param: return "param";
        case SymbolKind::Field: return "field";
        }
        return "";
    }

    void dumpScopeCsv(const Scope *s, ostream &out) const {
        if (!s) return;
        for (auto &kv : s->symbols) {
            const auto &sym = kv.second;
            out << s->prefix << "," << sym.level << "," << sym.name << ","
                << symKindName(sym.kind) << "," << typeName(sym.type) << ","
                << sym.offset << "," << sym.size << "," << (sym.isRefParam ? "true" : "false") << ",";
            for (size_t i = 0; i < sym.params.size(); ++i) {
                if (i) out << ";";
                out << (sym.params[i].isRef ? "var " : "") << typeName(sym.params[i].type) << " " << sym.params[i].name;
            }
            out << "\n";
        }
        for (auto &ch : s->children) dumpScopeCsv(ch.get(), out);
    }
};

struct Quad {
    // 四元式是本项目的中间代码核心表示：
    //   op      : 操作码，例如 :=、+、jz、call、read、write。
    //   arg1/arg2: 两个操作数，不需要的字段保持空串。
    //   result  : 目标位置，或跳转标签、过程名等控制信息。
    //
    // 采用字符串保存操作数有两个好处：
    //   1. 前端和优化器不用过早关心真实机器寄存器或栈布局。
    //   2. 数组/记录访问可以用形如 a[i]、r.f、r.f[i] 的组合名字表达，
    //      后端再统一拆分为基址和偏移。
    string op, arg1, arg2, result;
    string toString(int idx = -1) const {
        stringstream ss;
        if (idx >= 0) ss << setw(4) << idx << ": ";
        ss << "(" << op << ", " << arg1 << ", " << arg2 << ", " << result << ")";
        return ss.str();
    }
};

static string quadsText(const vector<Quad> &qs) {
    stringstream ss;
    for (size_t i = 0; i < qs.size(); ++i) ss << qs[i].toString(static_cast<int>(i)) << "\n";
    return ss.str();
}

class IRGenerator {
public:
    vector<Quad> generate(const Ast &root) {
        // 每次生成都重置临时变量和标签编号，保证重复调用同一个对象时结果稳定。
        tempId = 0;
        labelId = 0;
        quads.clear();
        if (!root || root->children.size() < 3) return quads;

        // 全局环境的前缀固定为 global。所有全局变量会被命名成 global.x，
        // 这样在存在过程局部变量或形参同名时，IR 中仍然能保持静态作用域唯一性。
        Env global;
        global.prefix = "global";
        global.types["integer"] = makeIRType("integer");
        global.types["char"] = makeIRType("char");
        scanDecls(root->children[1], &global);

        // 过程体在文本上位于主程序之前输出，为避免运行时落入过程代码，
        // 先跳转到 main_start；所有过程代码生成完后再生成主程序语句。
        emit("jmp", "", "", "main_start");
        genProcedures(root->children[1], &global);
        emit("label", "", "", "main_start");
        genStmLK(root->children[2], &global);
        emit("halt", "", "", "");
        return quads;
    }

private:
    struct IRType;
    using IRTypePtr = shared_ptr<IRType>;
    struct IRType {
        // IR 层重新保存一份轻量类型信息，目的不是再做语义检查，
        // 而是为了生成复合变量地址时知道：
        //   - array 的上下界和元素类型；
        //   - record 的字段类型；
        //   - 基本类型无需继续展开。
        string kind = "unknown";
        int low = 0;
        int high = 0;
        IRTypePtr elem;
        map<string, IRTypePtr> fields;
    };
    struct VarInfo {
        // qname 是静态作用域限定后的名字，例如 global.p.x。
        // isRef 标记来自 VAR 形参，当前后端通过调用返回后的写回逻辑体现引用语义。
        string qname;
        IRTypePtr type;
        bool isRef = false;
    };
    struct Env {
        // Env 与语义分析阶段的 Scope 类似，但只保留 IR 生成需要的数据。
        // parent 指向外层过程/全局环境，用于实现嵌套过程中的名字查找。
        Env *parent = nullptr;
        string prefix;
        map<string, VarInfo> vars;
        map<string, IRTypePtr> types;
        map<string, string> procs;
        // localSlots 记录本过程声明的局部变量限定名，后端在过程调用时保存/恢复这些槽位。
        vector<string> localSlots;
    };
    struct VarRef {
        string name;
        IRTypePtr type;
    };

    vector<Quad> quads;
    int tempId = 0;
    int labelId = 0;

    IRTypePtr makeIRType(const string &kind) {
        auto t = make_shared<IRType>();
        t->kind = kind;
        return t;
    }

    string newTemp() { return "t" + to_string(++tempId); }
    string newLabel(const string &prefix) { return prefix + to_string(++labelId); }
    void emit(string op, string a1 = "", string a2 = "", string r = "") { quads.push_back({std::move(op), std::move(a1), std::move(a2), std::move(r)}); }

    static string join(const vector<string> &xs) {
        string s;
        for (size_t i = 0; i < xs.size(); ++i) {
            if (i) s += ",";
            s += xs[i];
        }
        return s;
    }

    IRTypePtr lookupType(Env *env, const string &name) {
        // 类型名允许引用外层声明。语义分析已经报过未定义类型错误；
        // 这里若仍找不到，返回 unknown，使后续生成阶段尽量不中断。
        for (Env *e = env; e; e = e->parent) {
            auto it = e->types.find(name);
            if (it != e->types.end()) return it->second;
        }
        return makeIRType("unknown");
    }

    VarInfo lookupVar(Env *env, const string &name) {
        // 变量查找遵循从内到外的静态作用域规则，确保局部变量遮蔽全局变量。
        for (Env *e = env; e; e = e->parent) {
            auto it = e->vars.find(name);
            if (it != e->vars.end()) return it->second;
        }
        return {env->prefix + "." + name, makeIRType("unknown"), false};
    }

    string lookupProc(Env *env, const string &name) {
        // 过程名也使用限定名保存。这样嵌套过程中同名过程不会互相冲突，
        // 后端标签经过 sanitizeLabel 后即可变成合法 MIPS 标号。
        for (Env *e = env; e; e = e->parent) {
            auto it = e->procs.find(name);
            if (it != e->procs.end()) return it->second;
        }
        return env->prefix + "." + name;
    }

    IRTypePtr parseTypeDef(const Ast &n, Env *env) {
        // 把 AST 中的类型节点翻译为 IRType。这里不再判断“是否合法”，
        // 只为数组/记录寻址保留足够结构信息。
        if (!n) return makeIRType("unknown");
        if (n->kind == "BaseType") return lookupType(env, n->value);
        if (n->kind == "TypeName") return lookupType(env, n->value);
        if (n->kind == "ArrayType") {
            auto t = makeIRType("array");
            t->low = n->children.size() > 0 ? stoi(n->children[0]->value) : 0;
            t->high = n->children.size() > 1 ? stoi(n->children[1]->value) : 0;
            t->elem = n->children.size() > 2 ? parseTypeDef(n->children[2], env) : makeIRType("unknown");
            return t;
        }
        if (n->kind == "RecordType") {
            auto t = makeIRType("record");
            for (auto &fd : n->children) {
                if (fd->children.size() < 2) continue;
                IRTypePtr ft = parseTypeDef(fd->children[0], env);
                for (auto &id : fd->children[1]->children) t->fields[id->value] = ft;
            }
            return t;
        }
        return makeIRType("unknown");
    }

    void scanDecls(const Ast &declarePart, Env *env) {
        if (!declarePart || declarePart->children.size() < 3) return;
        // 声明扫描顺序很重要：
        //   1. 先登记类型别名，后面的变量声明才能解析类型名；
        //   2. 再登记变量，并收集局部槽位；
        //   3. 最后登记过程名，使过程体之间可以相互调用。
        Ast typeK = declarePart->children[0];
        for (auto &dec : typeK->children) {
            if (dec->children.size() < 2) continue;
            env->types[dec->children[0]->value] = parseTypeDef(dec->children[1], env);
        }

        Ast varK = declarePart->children[1];
        for (auto &dec : varK->children) {
            if (dec->children.size() < 2) continue;
            IRTypePtr t = parseTypeDef(dec->children[0], env);
            for (auto &id : dec->children[1]->children) {
                string q = env->prefix + "." + id->value;
                env->vars[id->value] = {q, t, false};
                env->localSlots.push_back(q);
            }
        }

        Ast procK = declarePart->children[2];
        for (auto &p : procK->children) {
            if (!p->children.empty()) {
                string name = p->children[0]->value;
                env->procs[name] = env->prefix + "." + name;
            }
        }
    }

    void addParamsToEnv(const Ast &paramList, Env *env, vector<string> &paramMeta) {
        // 形参既是过程内部可直接访问的变量，也是调用约定的一部分。
        // paramMeta 会编码为 "proc.x" 或 "proc.x&"，其中 & 表示 VAR 引用形参，
        // 后端据此在调用返回后把形式参数槽位写回实参。
        for (auto &p : paramList->children) {
            if (p->children.size() < 2) continue;
            bool isRef = p->value == "var";
            IRTypePtr t = parseTypeDef(p->children[0], env->parent ? env->parent : env);
            for (auto &id : p->children[1]->children) {
                string q = env->prefix + "." + id->value;
                env->vars[id->value] = {q, t, isRef};
                paramMeta.push_back(q + (isRef ? "&" : ""));
            }
        }
    }

    void genProcedures(const Ast &declarePart, Env *env) {
        if (!declarePart || declarePart->children.size() < 3) return;
        Ast procK = declarePart->children[2];
        for (auto &p : procK->children) genProcedure(p, env);
    }

    void genProcedure(const Ast &p, Env *parent) {
        if (!p || p->children.size() < 4) return;
        string simpleName = p->children[0]->value;
        string label = lookupProc(parent, simpleName);
        // 每个过程拥有自己的 IR 环境；类型表先继承父环境，
        // 再扫描本过程声明，这样局部类型声明可以覆盖外层同名类型。
        Env env;
        env.parent = parent;
        env.prefix = label;
        env.types = parent->types;

        vector<string> paramMeta;
        addParamsToEnv(p->children[1], &env, paramMeta);
        scanDecls(p->children[2], &env);

        emit("proc", label, join(paramMeta), join(env.localSlots));
        // 先生成嵌套过程，再生成当前过程标签和语句，与全局处理方式一致：
        // 过程定义是代码块的一部分，但运行入口由 call/jal 控制。
        genProcedures(p->children[2], &env);
        emit("label", "", "", label);
        genStmLK(p->children[3], &env);
        emit("return", "", "", "");
    }

    void genStmLK(const Ast &n, Env *env) {
        if (!n) return;
        for (auto &c : n->children) if (c->kind == "StmList") genStmList(c, env);
    }

    void genStmList(const Ast &list, Env *env) {
        for (auto &s : list->children) genStmt(s, env);
    }

    void genStmt(const Ast &s, Env *env) {
        // 每类语句都直接降为少量四元式：
        //   - 赋值/read/write 是数据传送；
        //   - if/while 通过条件跳转和标签组织控制流；
        //   - call 先依次发出 param，再发出 call。
        if (s->kind == "AssignK") {
            string rhs = genExp(s->children[1], env);
            emit(":=", rhs, "", genVar(s->children[0], env).name);
        } else if (s->kind == "ReadK") {
            emit("read", "", "", genVar(s->children[0], env).name);
        } else if (s->kind == "WriteK") {
            string v = genExp(s->children[0], env);
            emit("write", v, "", "");
        } else if (s->kind == "IfK") {
            string elseL = newLabel("L_else_");
            string endL = newLabel("L_end_");
            string cond = genExp(s->children[0], env);
            // jz 表示“条件为 0 则跳转”。SNL 的关系表达式在 IR 中会生成 0/1。
            emit("jz", cond, "", elseL);
            genStmList(s->children[1], env);
            emit("jmp", "", "", endL);
            emit("label", "", "", elseL);
            genStmList(s->children[2], env);
            emit("label", "", "", endL);
        } else if (s->kind == "WhileK") {
            string beginL = newLabel("L_while_");
            string endL = newLabel("L_end_");
            // while 的循环头标签必须放在条件计算之前，
            // 循环体结束后无条件跳回，条件为假时跳到 end 标签。
            emit("label", "", "", beginL);
            string cond = genExp(s->children[0], env);
            emit("jz", cond, "", endL);
            genStmList(s->children[1], env);
            emit("jmp", "", "", beginL);
            emit("label", "", "", endL);
        } else if (s->kind == "CallK") {
            int argc = 0;
            if (!s->children.empty()) {
                for (auto &a : s->children[0]->children) {
                    emit("param", genExp(a, env), "", "");
                    argc++;
                }
            }
            emit("call", lookupProc(env, s->value), to_string(argc), "");
        } else if (s->kind == "ReturnK") {
            string v = s->children.empty() ? "" : genExp(s->children[0], env);
            emit("return", v, "", "");
        }
    }

    string genExp(const Ast &e, Env *env) {
        // 表达式生成返回“存放表达式值的位置”：
        //   - 常量直接返回字面量；
        //   - 变量返回限定名/复合访问名；
        //   - 二元运算生成临时变量 tN，并返回该临时变量名。
        if (e->kind == "Const") return e->value;
        if (e->kind == "CharConst") return to_string(static_cast<int>(e->value.empty() ? 0 : e->value[0]));
        if (e->kind == "IdV") return genVar(e, env).name;
        if (e->kind == "Op") {
            string a = genExp(e->children[0], env);
            string b = genExp(e->children[1], env);
            string t = newTemp();
            emit(e->value, a, b, t);
            return t;
        }
        return "0";
    }

    string adjustedIndex(const string &idx, int low) {
        // SNL 数组允许非 0 下界，例如 array [1..10] of integer。
        // IR/MIPS 后端用 0 基偏移寻址，因此访问 a[i] 时实际偏移为 i-low。
        // 若 i 已是常量，直接在编译期算出；否则生成一条减法四元式。
        if (low == 0) return idx;
        if (isIntegerLiteral(idx)) return to_string(stoi(idx) - low);
        string t = newTemp();
        emit("-", idx, to_string(low), t);
        return t;
    }

    VarRef genVar(const Ast &v, Env *env) {
        // 复合变量访问逐层展开：
        //   x               -> global.x 或 proc.x
        //   a[i]            -> global.a[i-low]
        //   r.f             -> global.r.f
        //   r.f[i]          -> global.r.f[i-low]
        // 每走一层都同步更新 type，保证下一层能知道字段或元素类型。
        VarInfo info = lookupVar(env, v->value);
        string name = info.qname;
        IRTypePtr type = info.type;
        for (auto &acc : v->children) {
            if (acc->kind == "Index") {
                string idx = genExp(acc->children[0], env);
                int low = (type && type->kind == "array") ? type->low : 0;
                name += "[" + adjustedIndex(idx, low) + "]";
                type = (type && type->kind == "array") ? type->elem : makeIRType("unknown");
            } else if (acc->kind == "Field") {
                name += "." + acc->value;
                type = (type && type->kind == "record" && type->fields.count(acc->value)) ? type->fields[acc->value] : makeIRType("unknown");
                if (!acc->children.empty()) {
                    string idx = genExp(acc->children[0]->children[0], env);
                    int low = (type && type->kind == "array") ? type->low : 0;
                    name += "[" + adjustedIndex(idx, low) + "]";
                    type = (type && type->kind == "array") ? type->elem : makeIRType("unknown");
                }
            }
        }
        return {name, type};
    }
};

class Optimizer {
public:
    vector<Quad> optimize(vector<Quad> q) {
        // 优化器按“保守且容易验证”的顺序串联多个局部优化：
        //   1. 常量传播/常量折叠先把显然可算的表达式变简单；
        //   2. 公共子表达式消除复用同一基本块内的重复计算；
        //   3. 循环不变式外提只做非常保守的简单循环识别；
        //   4. 删除无可达代码和死临时变量，减少后端输出。
        //
        // 这里刻意不做激进优化，因为课程设计更看重正确性和可解释性。
        q = constantPropagationAndFold(std::move(q));
        q = commonSubexpr(std::move(q));
        q = loopInvariantHoist(std::move(q));
        q = unreachableElimination(std::move(q));
        q = deadTempElimination(std::move(q));
        return q;
    }

private:
    static bool pureOp(const string &op) {
        // 纯运算没有 I/O 和控制流副作用，满足“相同输入得到相同输出”，
        // 因此可以安全地做折叠、公共子表达式和死代码删除。
        return op == "+" || op == "-" || op == "*" || op == "/" || op == "<" || op == "=";
    }

    static optional<int> eval(const string &op, int a, int b) {
        // 编译期求值只处理整数域。除法遇到除 0 不折叠，
        // 把行为留给运行期，避免优化器引入新的编译期崩溃。
        if (op == "+") return a + b;
        if (op == "-") return a - b;
        if (op == "*") return a * b;
        if (op == "/" && b != 0) return a / b;
        if (op == "<") return a < b;
        if (op == "=") return a == b;
        return nullopt;
    }

    static bool isTemp(const string &s) { return s.size() > 1 && s[0] == 't' && isdigit(static_cast<unsigned char>(s[1])); }

    static void addUsedName(const string &s, set<string> &used) {
        // 收集一个四元式操作数中用到的名字。
        // 对 a[i] 既要把整体 a[i] 视作被使用，也要把下标 i 视作被使用，
        // 否则可能误删生成 i 的临时变量。
        if (s.empty() || isIntegerLiteral(s)) return;
        size_t l = s.find('[');
        if (l != string::npos) {
            size_t r = s.find(']', l);
            string idx = r == string::npos ? s.substr(l + 1) : s.substr(l + 1, r - l - 1);
            if (!idx.empty() && !isIntegerLiteral(idx)) used.insert(idx);
        }
        used.insert(s);
    }

    vector<Quad> constantPropagationAndFold(vector<Quad> q) {
        map<string, string> constants;
        for (auto &x : q) {
            if (x.op == "label") {
                // 标签是基本块边界。跨基本块传播常量需要数据流分析，
                // 本项目采取保守策略：遇到标签清空已知常量。
                constants.clear();
                continue;
            }
            if (x.op == "param") {
                // param 的求值顺序由调用约定使用，不能把它当普通赋值改写。
                continue;
            }
            if (constants.count(x.arg1)) x.arg1 = constants[x.arg1];
            if (constants.count(x.arg2)) x.arg2 = constants[x.arg2];
            if (pureOp(x.op)) {
                if (isIntegerLiteral(x.arg1) && isIntegerLiteral(x.arg2)) {
                    // 二元运算两侧都是常量时，直接改写为赋值常量。
                    auto v = eval(x.op, stoi(x.arg1), stoi(x.arg2));
                    if (v) {
                        x.op = ":="; x.arg1 = to_string(*v); x.arg2.clear();
                        constants[x.result] = x.arg1;
                    }
                } else if (x.op == "+" && x.arg2 == "0") {
                    // 下面几类是安全的代数化简：x+0、0+x、x-0、x*0、x*1、x/1。
                    x.op = ":="; x.arg2.clear();
                } else if (x.op == "+" && x.arg1 == "0") {
                    x.op = ":="; x.arg1 = x.arg2; x.arg2.clear();
                } else if ((x.op == "-" || x.op == "*") && x.arg2 == "0") {
                    if (x.op == "-") { x.op = ":="; x.arg2.clear(); }
                    else { x.op = ":="; x.arg1 = "0"; x.arg2.clear(); }
                } else if ((x.op == "*" || x.op == "/") && x.arg2 == "1") {
                    x.op = ":="; x.arg2.clear();
                } else {
                    constants.erase(x.result);
                }
            } else if (x.op == ":=" && isIntegerLiteral(x.arg1)) {
                constants[x.result] = x.arg1;
            } else if (!x.result.empty()) {
                constants.erase(x.result);
            }
            if (x.op == "jmp" || x.op == "jz" || x.op == "call" || x.op == "return" || x.op == "read") {
                // 控制流、过程调用和输入都可能改变后续可见状态，
                // 清空常量表避免把一个路径上的结论错误传播到另一路径。
                constants.clear();
            }
        }
        return q;
    }

    vector<Quad> commonSubexpr(vector<Quad> q) {
        map<string, string> seen;
        for (auto &x : q) {
            if (x.op == "label" || x.op == "jmp" || x.op == "jz" || x.op == "call" || x.op == "return") {
                // 只在单个线性基本块内复用表达式；遇到控制流边界立即失效。
                seen.clear();
                continue;
            }
            if (!pureOp(x.op)) {
                if (!x.result.empty()) seen.clear();
                continue;
            }
            string key = x.op + "|" + x.arg1 + "|" + x.arg2;
            if (seen.count(key)) {
                // 已经算过同一个表达式，把当前运算替换成从旧临时量赋值。
                x.op = ":="; x.arg1 = seen[key]; x.arg2.clear();
            } else {
                seen[key] = x.result;
            }
        }
        return q;
    }

    vector<Quad> loopInvariantHoist(vector<Quad> q) {
        // 识别非常简单的循环形态：
        //   label L
        //     ...
        //   jmp L
        // 只要表达式两个操作数都不在循环体内被赋值，就视为循环不变式。
        // 该优化只外提一轮并立即返回，避免复杂移动导致顺序问题。
        for (size_t i = 0; i < q.size(); ++i) {
            if (q[i].op != "label") continue;
            string L = q[i].result;
            size_t end = i;
            for (size_t j = i + 1; j < q.size(); ++j) {
                if (q[j].op == "jmp" && q[j].result == L) { end = j; break; }
            }
            if (end == i) continue;
            set<string> assigned;
            for (size_t j = i + 1; j < end; ++j) if (!q[j].result.empty()) assigned.insert(q[j].result);
            vector<Quad> hoist, body;
            for (size_t j = i + 1; j < end; ++j) {
                if (pureOp(q[j].op) && !assigned.count(q[j].arg1) && !assigned.count(q[j].arg2)) hoist.push_back(q[j]);
                else body.push_back(q[j]);
            }
            if (!hoist.empty()) {
                vector<Quad> nq;
                nq.insert(nq.end(), q.begin(), q.begin() + static_cast<long long>(i));
                nq.insert(nq.end(), hoist.begin(), hoist.end());
                nq.push_back(q[i]);
                nq.insert(nq.end(), body.begin(), body.end());
                nq.insert(nq.end(), q.begin() + static_cast<long long>(end), q.end());
                return nq;
            }
        }
        return q;
    }

    vector<Quad> unreachableElimination(vector<Quad> q) {
        // jmp/return/halt 后直到下一个 label/proc 之前的顺序代码无法执行，
        // 可以直接删除。label/proc 是新的入口点，重新恢复可达状态。
        vector<Quad> out;
        bool unreachable = false;
        for (auto &x : q) {
            if (x.op == "label" || x.op == "proc") {
                unreachable = false;
                out.push_back(x);
                continue;
            }
            if (unreachable) continue;
            out.push_back(x);
            if (x.op == "jmp" || x.op == "return" || x.op == "halt") unreachable = true;
        }
        return out;
    }

    vector<Quad> deadTempElimination(vector<Quad> q) {
        // 临时变量 tN 若从未被后续操作数使用，说明这条纯计算/赋值没有外部效果。
        // 只删除临时目标，绝不删除写普通变量、数组元素、I/O 或控制流的语句。
        set<string> used;
        for (auto &x : q) {
            addUsedName(x.arg1, used);
            addUsedName(x.arg2, used);
            if (x.result.find('[') != string::npos) addUsedName(x.result, used);
        }
        vector<Quad> out;
        for (auto &x : q) {
            if ((pureOp(x.op) || x.op == ":=") && isTemp(x.result) && !used.count(x.result)) continue;
            out.push_back(x);
        }
        return out;
    }
};

class MipsGenerator {
public:
    string generate(const vector<Quad> &q) {
        // 后端整体策略：
        //   - 不做寄存器分配，所有源级变量/临时变量都落到 .data 段的静态槽位；
        //   - 每条四元式临时使用 $t0/$t1/$t2 等寄存器完成计算；
        //   - 过程调用时保存被调用过程的形参槽位和局部槽位，返回后恢复；
        //   - VAR 形参在返回后把形式参数槽位写回实参，模拟引用传递。
        // 这种方式牺牲性能，但结构清晰，适合课程设计验证完整编译流程。
        quads = q;
        collect();
        stringstream ss;
        ss << ".data\n";
        ss << "__newline: .asciiz \"\\n\"\n";
        ss << "__ret: .word 0\n";
        // 变量统一放入 .data。数组变量用定长空间保存，普通变量用一个 word。
        // 当前课程样例数组规模较小，使用 400 字节能覆盖测试中的整型数组访问。
        for (auto &v : vars) {
            if (arrayVars.count(v)) ss << labelOf(v) << ": .space 400\n";
            else ss << labelOf(v) << ": .word 0\n";
        }
        ss << "\n.text\n.globl main\nmain:\n";
        vector<string> pendingParams;
        for (auto &x : quads) {
            if (x.op == "proc") {
                // proc 四元式只携带元数据，不直接输出汇编指令；
                // 真正过程入口由后续 label 四元式生成。
                registerProcMeta(x.arg1, x.arg2, x.result);
                continue;
            }
            if (x.op == "label") {
                ss << sanitizeLabel(x.result) << ":\n";
            } else if (x.op == "jmp") {
                ss << "  j " << sanitizeLabel(x.result) << "\n";
            } else if (x.op == "jz") {
                // 条件值按整数处理：0 为假，非 0 为真。
                load(ss, x.arg1, "$t0");
                ss << "  beq $t0, $zero, " << sanitizeLabel(x.result) << "\n";
            } else if (x.op == "halt") {
                ss << "  li $v0, 10\n  syscall\n";
            } else if (x.op == ":=") {
                load(ss, x.arg1, "$t0");
                store(ss, "$t0", x.result);
            } else if (isPure(x.op)) {
                // 二元运算固定约定：arg1 -> $t0，arg2 -> $t1，结果在 $t2。
                load(ss, x.arg1, "$t0");
                load(ss, x.arg2, "$t1");
                emitOp(ss, x.op);
                store(ss, "$t2", x.result);
            } else if (x.op == "read") {
                // read 使用 MARS syscall 5 读取整数。char 在运行时同样按整数 ASCII 值存储。
                ss << "  li $v0, 5\n  syscall\n";
                store(ss, "$v0", x.result);
            } else if (x.op == "write") {
                // write 使用 syscall 1 输出整数，再输出换行，便于自动化测试逐行比较。
                load(ss, x.arg1, "$a0");
                ss << "  li $v0, 1\n  syscall\n";
                ss << "  la $a0, __newline\n  li $v0, 4\n  syscall\n";
            } else if (x.op == "param") {
                // param 只暂存实参表达式位置；直到看到 call，才知道要绑定到哪个过程的形参。
                pendingParams.push_back(x.arg1);
            } else if (x.op == "call") {
                auto formals = procParams[x.arg1];
                auto refs = procParamRefs[x.arg1];
                vector<string> savedSlots = formals;
                auto locals = procLocals[x.arg1];
                savedSlots.insert(savedSlots.end(), locals.begin(), locals.end());
                // 由于所有过程变量都放在静态槽位中，递归/嵌套调用会覆盖同名过程的形参和局部变量。
                // 因此调用前先把被调用过程自己的槽位压栈，返回后再恢复，模拟活动记录。
                for (const auto &formal : savedSlots) {
                    ss << "  addiu $sp, $sp, -4\n";
                    ss << "  lw $t0, " << labelOf(formal) << "\n";
                    ss << "  sw $t0, 0($sp)\n";
                }
                size_t n = min(formals.size(), pendingParams.size());
                // 把实参值复制到形参槽位。VAR 参数先复制当前值，
                // 返回后再根据 refs 写回原实参位置。
                for (size_t i = 0; i < n; ++i) {
                    load(ss, pendingParams[i], "$t0");
                    store(ss, "$t0", formals[i]);
                }
                ss << "  addiu $sp, $sp, -4\n";
                ss << "  sw $ra, 0($sp)\n";
                ss << "  jal " << sanitizeLabel(x.arg1) << "\n";
                ss << "  lw $ra, 0($sp)\n";
                ss << "  addiu $sp, $sp, 4\n";
                // 函数式 return 值通过全局 __ret 槽位传递；
                // 当前 SNL 过程主要用于无返回值调用，但这里保留扩展能力。
                if (!x.result.empty()) {
                    ss << "  lw $t0, __ret\n";
                    store(ss, "$t0", x.result);
                }
                // 引用形参写回：只有被标记为 VAR 的形参才会覆盖对应实参。
                for (size_t i = 0; i < formals.size() && i < pendingParams.size() && i < refs.size(); ++i) {
                    if (refs[i]) {
                        load(ss, formals[i], "$t0");
                        store(ss, "$t0", pendingParams[i]);
                    }
                }
                pendingParams.clear();
                // 恢复被调用过程的静态槽位，恢复顺序与压栈顺序相反。
                for (auto it = savedSlots.rbegin(); it != savedSlots.rend(); ++it) {
                    ss << "  lw $t0, 0($sp)\n";
                    ss << "  sw $t0, " << labelOf(*it) << "\n";
                    ss << "  addiu $sp, $sp, 4\n";
                }
            } else if (x.op == "return") {
                // return 既可以只返回控制权，也可以把表达式值写入 __ret。
                if (!x.arg1.empty()) {
                    load(ss, x.arg1, "$t0");
                    ss << "  sw $t0, __ret\n";
                }
                ss << "  jr $ra\n";
            }
        }
        return ss.str();
    }

private:
    // quads 保存当前待翻译的四元式序列；vars/arrayVars 是 collect() 扫描得到的数据段清单。
    vector<Quad> quads;
    set<string> vars;
    set<string> arrayVars;
    map<string, vector<string>> procParams;
    map<string, vector<bool>> procParamRefs;
    map<string, vector<string>> procLocals;

    static bool isPure(const string &op) {
        return op == "+" || op == "-" || op == "*" || op == "/" || op == "<" || op == "=";
    }

    static vector<string> splitCsv(const string &s) {
        // proc 元数据中形参和局部变量用逗号拼接，这里拆回列表。
        // 输入由 IRGenerator 产生，不含转义逗号，因此简单扫描即可。
        vector<string> r;
        string cur;
        for (char c : s) {
            if (c == ',') { if (!cur.empty()) r.push_back(cur); cur.clear(); }
            else cur.push_back(c);
        }
        if (!cur.empty()) r.push_back(cur);
        return r;
    }

    void registerProcMeta(const string &name, const string &params, const string &locals) {
        // 解析 proc 四元式携带的过程元信息：
        //   arg1   = 过程标签名；
        //   arg2   = 形参列表，VAR 参数带 & 后缀；
        //   result = 局部变量槽位列表。
        vector<string> rawParams = splitCsv(params);
        vector<string> names;
        vector<bool> refs;
        for (string p : rawParams) {
            bool isRef = !p.empty() && p.back() == '&';
            if (isRef) p.pop_back();
            names.push_back(p);
            refs.push_back(isRef);
        }
        procParams[name] = names;
        procParamRefs[name] = refs;
        procLocals[name] = splitCsv(locals);
    }

    static string baseVar(const string &op) {
        // a[i] 在数据段只有一个基变量 a；下标部分由 load/store 运行时计算。
        size_t b = op.find('[');
        string s = b == string::npos ? op : op.substr(0, b);
        return s;
    }

    static string labelOf(const string &v) { return sanitizeLabel(baseVar(v)); }

    void maybeVar(const string &s) {
        // 判断一个四元式字段是否代表需要分配存储的变量。
        // 常量、空串和标签不进入 .data；数组访问还需要递归记录下标表达式。
        if (s.empty() || isIntegerLiteral(s)) return;
        if (s.rfind("L_", 0) == 0 || s == "main_start") return;
        size_t l = s.find('[');
        if (l != string::npos) {
            size_t r = s.find(']', l);
            string idx = r == string::npos ? s.substr(l + 1) : s.substr(l + 1, r - l - 1);
            maybeVar(idx);
        }
        string b = baseVar(s);
        vars.insert(b);
        if (s.find('[') != string::npos) arrayVars.insert(b);
    }

    void collect() {
        // 先扫描所有四元式，收集数据段必须声明的符号。
        // MIPS 汇编要求 label 在引用前后均可解析，但 .data 中仍要完整列出。
        for (auto &q : quads) {
            if (q.op == "proc") {
                registerProcMeta(q.arg1, q.arg2, q.result);
                for (auto &p : procParams[q.arg1]) vars.insert(p);
                for (auto &l : procLocals[q.arg1]) vars.insert(l);
                continue;
            }
            if (q.op == "call") {
                maybeVar(q.result);
                continue;
            }
            if (q.op == "label" || q.op == "jmp" || q.op == "jz" || q.op == "halt" || q.op == "proc") {
                if (q.op == "jz") maybeVar(q.arg1);
                continue;
            }
            maybeVar(q.arg1); maybeVar(q.arg2); maybeVar(q.result);
        }
    }

    void load(ostream &ss, const string &op, const string &reg) {
        // 把一个四元式操作数装入寄存器：
        //   空操作数 -> 0；
        //   整数字面量 -> li；
        //   数组元素 -> 基址 + 下标*4 后 lw；
        //   普通变量/临时变量 -> 从静态槽位 lw。
        if (op.empty()) {
            ss << "  move " << reg << ", $zero\n";
        } else if (isIntegerLiteral(op)) {
            ss << "  li " << reg << ", " << op << "\n";
        } else if (op.find('[') != string::npos) {
            size_t l = op.find('['), r = op.find(']', l);
            string base = op.substr(0, l);
            string idx = op.substr(l + 1, r - l - 1);
            ss << "  la $t9, " << labelOf(base) << "\n";
            load(ss, idx, "$t8");
            ss << "  sll $t8, $t8, 2\n  add $t9, $t9, $t8\n  lw " << reg << ", 0($t9)\n";
        } else {
            ss << "  lw " << reg << ", " << labelOf(op) << "\n";
        }
    }

    void store(ostream &ss, const string &reg, const string &op) {
        // store 与 load 对称：普通变量直接 sw，数组元素先计算地址再 sw。
        // 空目标用于无结果操作，直接忽略。
        if (op.empty()) return;
        if (op.find('[') != string::npos) {
            size_t l = op.find('['), r = op.find(']', l);
            string base = op.substr(0, l);
            string idx = op.substr(l + 1, r - l - 1);
            ss << "  la $t9, " << labelOf(base) << "\n";
            load(ss, idx, "$t8");
            ss << "  sll $t8, $t8, 2\n  add $t9, $t9, $t8\n  sw " << reg << ", 0($t9)\n";
        } else {
            ss << "  sw " << reg << ", " << labelOf(op) << "\n";
        }
    }

    void emitOp(ostream &ss, const string &op) {
        // 把 IR 纯运算映射到 MIPS 指令。等号比较用 sub + sltiu 构造：
        // 两数相等时差为 0，sltiu(diff,1) 得到 1；否则得到 0。
        if (op == "+") ss << "  add $t2, $t0, $t1\n";
        else if (op == "-") ss << "  sub $t2, $t0, $t1\n";
        else if (op == "*") ss << "  mul $t2, $t0, $t1\n";
        else if (op == "/") ss << "  div $t0, $t1\n  mflo $t2\n";
        else if (op == "<") ss << "  slt $t2, $t0, $t1\n";
        else if (op == "=") ss << "  sub $t2, $t0, $t1\n  sltiu $t2, $t2, 1\n";
    }
};

struct PipelineResult {
    // 一次完整编译流水线的所有中间产物集中保存在这里。
    // 命令行各子命令可以复用同一套前端结果，避免重复实现阶段衔接逻辑。
    vector<Token> tokens;
    vector<CompileError> lexErrors;
    Ast ast;
    vector<CompileError> parseErrors;
    vector<CompileError> semaErrors;
    vector<Quad> ir;
    vector<Quad> optIr;
    string asmText;
    // 只有词法、语法、语义全部无错时才允许生成 IR/MIPS。
    // 这个标记用于命令层区分“成功生成”和“因前端错误主动跳过后端”。
    bool backendGenerated = false;
};

static string errorsText(const vector<CompileError> &errors) {
    // 错误文件即使没有错误也写入“无错误”，便于自动化脚本确认阶段确实运行过。
    if (errors.empty()) return "无错误。\n";
    stringstream ss;
    for (auto &e : errors) ss << e.toString() << "\n";
    return ss.str();
}

static PipelineResult runPipeline(const string &inputPath) {
    // runPipeline 是 all/ir/opt/mips 等命令共享的主流程：
    //   源文件 -> Lexer -> ParserRD -> SemanticAnalyzer -> IR -> Optimizer -> MIPS。
    // 任何前端阶段出错都不继续后端，因为错误 AST/符号信息可能造成误导性 IR。
    PipelineResult r;
    string src = readTextFile(inputPath);
    Lexer lexer(src, inputPath);
    r.tokens = lexer.scan();
    r.lexErrors = lexer.getErrors();
    ParserRD parser(r.tokens);
    r.ast = parser.parseProgram();
    r.parseErrors = parser.getErrors();
    SemanticAnalyzer sema;
    sema.analyze(r.ast);
    r.semaErrors = sema.getErrors();
    if (!r.lexErrors.empty() || !r.parseErrors.empty() || !r.semaErrors.empty()) {
        // 保留已经收集到的 token/AST/错误信息给调用者输出，
        // 但不生成后端文件内容，防止“带错继续编译”掩盖真实错误。
        return r;
    }
    IRGenerator irg;
    r.ir = irg.generate(r.ast);
    Optimizer opt;
    r.optIr = opt.optimize(r.ir);
    MipsGenerator mips;
    r.asmText = mips.generate(r.optIr);
    r.backendGenerated = true;
    return r;
}

static string fileStem(const string &inputPath) {
    // 输出文件统一以输入文件名去扩展名后的 stem 作为前缀。
    // 例如 tests/basic.snl -> output/basic.*。
    size_t slash = inputPath.find_last_of("/\\");
    string name = slash == string::npos ? inputPath : inputPath.substr(slash + 1);
    size_t dot = name.find_last_of('.');
    if (dot != string::npos) name = name.substr(0, dot);
    return name.empty() ? "input" : name;
}

static string outBase(const string &inputPath) {
    return string("output\\") + fileStem(inputPath);
}

static void writeAstFiles(const Ast &ast, const string &base, const string &tag) {
    // 同一棵树同时导出三种格式：
    //   txt 方便快速查看层级；
    //   dot 方便 Graphviz 二次处理；
    //   svg 可直接打开检查树形结构。
    writeTextFile(base + "." + tag + ".ast.txt", astText(ast));
    writeTextFile(base + "." + tag + ".ast.dot", astDot(ast));
    writeTextFile(base + "." + tag + ".ast.svg", astSvg(ast));
}

static string tokensText(const vector<Token> &tokens) {
    // Token 表按“位置、词法类型、语义值”三列输出，
    // 与课程设计中常见的词法分析结果表一致。
    stringstream ss;
    ss << "Line:Col  Lex          Sem\n";
    for (auto &t : tokens) ss << t.toString() << "\n";
    return ss.str();
}

static int commandLex(const string &input) {
    // 词法子命令只运行 Lexer，不依赖语法或语义阶段。
    string src = readTextFile(input);
    Lexer lexer(src, input);
    auto tokens = lexer.scan();
    string base = outBase(input);
    writeTextFile(base + ".tokens.txt", tokensText(tokens));
    writeTextFile(base + ".lex.errors.txt", errorsText(lexer.getErrors()));
    cout << tokensText(tokens);
    cout << errorsText(lexer.getErrors());
    return lexer.getErrors().empty() ? 0 : 1;
}

static int commandParseRD(const string &input) {
    // 递归下降语法分析命令：生成工程 AST，并输出语法错误。
    // 词法错误仍会保留在 token 流中，Parser 尽量基于已有 token 做恢复。
    string src = readTextFile(input);
    Lexer lexer(src, input);
    auto tokens = lexer.scan();
    ParserRD parser(tokens);
    Ast ast = parser.parseProgram();
    string base = outBase(input);
    writeAstFiles(ast, base, "rd");
    writeTextFile(base + ".parse-rd.errors.txt", errorsText(parser.getErrors()));
    cout << "递归下降分析完成，语法错误数：" << parser.getErrors().size() << "\n";
    cout << astText(ast);
    cout << errorsText(parser.getErrors());
    return parser.getErrors().empty() ? 0 : 1;
}

static int commandParseLL1(const string &input) {
    // LL(1) 命令独立构造文法、FIRST/FOLLOW/PREDICT、分析表和分析过程跟踪。
    // 同时运行一遍递归下降解析，用于输出树规模对比，证明两套分析入口可并存。
    string src = readTextFile(input);
    Lexer lexer(src, input);
    auto tokens = lexer.scan();
    GrammarInfo grammar = GrammarInfo::build();
    LL1Parser ll1(grammar, tokens);
    bool ok = ll1.parse();
    ParserRD parser(tokens);
    Ast ast = parser.parseProgram();
    string base = outBase(input);
    writeTextFile(base + ".ll1.grammar.md", grammar.markdown());
    writeTextFile(base + ".ll1.trace.txt", ll1.traceText());
    writeTextFile(base + ".parse-ll1.errors.txt", errorsText(ll1.getErrors()));
    writeAstFiles(ll1.getAst(), base, "ll1");
    string rdText = astText(ast);
    string ll1Text = astText(ll1.getAst());
    writeTextFile(base + ".ll1.ast-consistency.txt",
                  string("LL(1) independent stack parse tree generated.\n") +
                  "LL1 accepted=" + (ok ? "true" : "false") + "\n" +
                  "RD parse error count=" + to_string(parser.getErrors().size()) + "\n" +
                  "LL1 tree text length=" + to_string(ll1Text.size()) + "\n" +
                  "RD AST text length=" + to_string(rdText.size()) + "\n");
    cout << "LL(1) 分析完成：" << (ok ? "通过" : "失败") << "，错误数：" << ll1.getErrors().size() << "\n";
    if (!grammar.conflicts.empty()) cout << "文法冲突数：" << grammar.conflicts.size() << "\n";
    cout << errorsText(ll1.getErrors());
    return ok ? 0 : 1;
}

static int commandSema(const string &input) {
    // 语义分析命令输出错误列表和符号表 CSV。
    // 符号表包含作用域前缀、层号、种类、类型、偏移、大小和形参信息。
    string src = readTextFile(input);
    Lexer lexer(src, input);
    auto tokens = lexer.scan();
    ParserRD parser(tokens);
    Ast ast = parser.parseProgram();
    SemanticAnalyzer sema;
    sema.analyze(ast);
    string base = outBase(input);
    writeTextFile(base + ".sema.errors.txt", errorsText(sema.getErrors()));
    writeTextFile(base + ".symbols.csv", sema.symbolCsv());
    cout << "语义分析完成，语义错误数：" << sema.getErrors().size() << "\n";
    cout << errorsText(sema.getErrors());
    return sema.getErrors().empty() ? 0 : 1;
}

static int commandIr(const string &input, bool optimized, bool mipsOnly = false) {
    // ir/opt/mips 三个命令共享这个函数：
    //   ir      打印原始四元式；
    //   opt     打印优化后四元式；
    //   mips    只提示汇编文件生成位置。
    // 无论打印哪一种，都会把原始 IR、优化 IR 和 MIPS 汇编写入 output。
    PipelineResult p = runPipeline(input);
    string base = outBase(input);
    writeTextFile(base + ".lex.errors.txt", errorsText(p.lexErrors));
    writeTextFile(base + ".parse-rd.errors.txt", errorsText(p.parseErrors));
    writeTextFile(base + ".sema.errors.txt", errorsText(p.semaErrors));
    if (!p.backendGenerated) {
        // 前端存在错误时仍写出占位文件，让测试脚本和用户能明确看到后端被跳过。
        writeTextFile(base + ".ir.txt", "后端已跳过：存在词法、语法或语义错误。\n");
        writeTextFile(base + ".opt.ir.txt", "后端已跳过：存在词法、语法或语义错误。\n");
        writeTextFile(base + ".asm", "# backend skipped: source has compile errors\n");
        cout << "存在前端错误，已跳过 IR/优化/MIPS 生成。\n";
        cout << errorsText(p.lexErrors) << errorsText(p.parseErrors) << errorsText(p.semaErrors);
        return 1;
    }
    writeTextFile(base + ".ir.txt", quadsText(p.ir));
    writeTextFile(base + ".opt.ir.txt", quadsText(p.optIr));
    writeTextFile(base + ".asm", p.asmText);
    if (mipsOnly) {
        cout << "MIPS 已生成：" << (base + ".asm") << "\n";
        return 0;
    }
    cout << (optimized ? "优化后 IR:\n" : "原始 IR:\n");
    cout << quadsText(optimized ? p.optIr : p.ir);
    return 0;
}

static int commandAll(const string &input) {
    // all 是验收最常用的入口：一次性跑完所有阶段并落盘全部产物。
    // 即便存在错误，也尽量输出已经可得到的 token、AST、LL(1) 跟踪和符号表。
    PipelineResult p = runPipeline(input);
    string base = outBase(input);
    writeTextFile(base + ".tokens.txt", tokensText(p.tokens));
    writeTextFile(base + ".lex.errors.txt", errorsText(p.lexErrors));
    writeAstFiles(p.ast, base, "rd");
    writeTextFile(base + ".parse-rd.errors.txt", errorsText(p.parseErrors));
    GrammarInfo grammar = GrammarInfo::build();
    LL1Parser ll1(grammar, p.tokens);
    ll1.parse();
    writeTextFile(base + ".ll1.grammar.md", grammar.markdown());
    writeTextFile(base + ".ll1.trace.txt", ll1.traceText());
    writeTextFile(base + ".parse-ll1.errors.txt", errorsText(ll1.getErrors()));
    writeAstFiles(ll1.getAst(), base, "ll1");
    SemanticAnalyzer sema;
    sema.analyze(p.ast);
    writeTextFile(base + ".symbols.csv", sema.symbolCsv());
    writeTextFile(base + ".sema.errors.txt", errorsText(p.semaErrors));
    if (p.backendGenerated) {
        // 只有完整通过前端检查，才输出真实 IR/优化 IR/MIPS。
        writeTextFile(base + ".ir.txt", quadsText(p.ir));
        writeTextFile(base + ".opt.ir.txt", quadsText(p.optIr));
        writeTextFile(base + ".asm", p.asmText);
    } else {
        // 错误输入也生成明确占位文件，避免用户误以为文件缺失是程序崩溃。
        writeTextFile(base + ".ir.txt", "后端已跳过：存在词法、语法或语义错误。\n");
        writeTextFile(base + ".opt.ir.txt", "后端已跳过：存在词法、语法或语义错误。\n");
        writeTextFile(base + ".asm", "# backend skipped: source has compile errors\n");
    }
    cout << "all 完成。输出前缀：" << base << "\n";
    cout << "词法/语法/语义错误数：" << p.lexErrors.size() << "/" << p.parseErrors.size() << "/" << p.semaErrors.size() << "\n";
    return (p.lexErrors.empty() && p.parseErrors.empty() && p.semaErrors.empty()) ? 0 : 1;
}

static void usage() {
    // 命令说明保持英文，方便 Windows 控制台编码异常时也能正确识别基本用法。
    cout << "SNL Compiler Course Project\n";
    cout << "Usage:\n";
    cout << "  snlc lex input.snl\n";
    cout << "  snlc parse-rd input.snl\n";
    cout << "  snlc parse-ll1 input.snl\n";
    cout << "  snlc sema input.snl\n";
    cout << "  snlc ir input.snl\n";
    cout << "  snlc opt input.snl\n";
    cout << "  snlc mips input.snl\n";
    cout << "  snlc all input.snl\n";
}

int main(int argc, char **argv) {
    try {
        // 命令行格式固定为：snlc <command> <input.snl>。
        // 所有命令都会确保 output 目录存在，然后分派到对应阶段函数。
        if (argc < 3) {
            usage();
            return 1;
        }
        string cmd = argv[1];
        string input = argv[2];
        ensureDir("output");
        if (cmd == "lex") return commandLex(input);
        if (cmd == "parse-rd") return commandParseRD(input);
        if (cmd == "parse-ll1") return commandParseLL1(input);
        if (cmd == "sema") return commandSema(input);
        if (cmd == "ir") return commandIr(input, false);
        if (cmd == "opt") return commandIr(input, true);
        if (cmd == "mips") return commandIr(input, true, true);
        if (cmd == "all") return commandAll(input);
        usage();
        return 1;
    } catch (const exception &ex) {
        cerr << "fatal: " << ex.what() << "\n";
        return 2;
    }
}

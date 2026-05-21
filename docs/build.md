# 构建说明

本文说明如何在 Windows 本地构建和验证本项目。项目主程序是 `snlc.exe`，源码入口为 `src\main.cpp`。

## 1. 环境要求

至少准备一个 C++17 编译环境：

- MinGW g++，或
- Visual Studio C++，或
- 其他支持 C++17 的 Windows C++ 编译器。

推荐额外安装：

- CMake 3.12 及以上，用于标准 CMake 构建。
- Java Runtime，用于运行 `Mars for Compile 2022.jar` 验证 MIPS 汇编。

检查命令：

```bat
g++ --version
cmake --version
java -version
```

如果没有 CMake，只要有 `g++`，仍可通过 `build.bat` 的回退路径完成构建。

## 2. 一键构建

在项目根目录执行：

```bat
build.bat
```

脚本逻辑：

1. 如果不存在 `build\`，先创建。
2. 检查当前环境是否存在 `cmake`。
3. 若存在 CMake，执行：

   ```bat
   cmake -S . -B build
   cmake --build build --config Release
   ```

4. 将生成的 `snlc.exe` 复制到项目根目录。
5. 若不存在 CMake，回退到：

   ```bat
   g++ -std=c++17 -O2 src\main.cpp -o snlc.exe
   ```

构建成功后根目录会出现或更新 `snlc.exe`。

## 3. 手工 CMake 构建

```bat
cmake -S . -B build
cmake --build build --config Release
```

不同生成器输出路径可能不同：

- Visual Studio 多配置生成器通常输出到 `build\Release\snlc.exe`。
- MinGW Makefiles 或 Ninja 可能输出到 `build\snlc.exe`。

`build.bat` 已处理这两种情况并复制到根目录。

## 4. 手工 g++ 构建

```bat
g++ -std=c++17 -O2 -Wall -Wextra -pedantic src\main.cpp -o snlc.exe
```

参数说明：

- `-std=c++17`：使用 C++17 标准。
- `-O2`：开启常规优化。
- `-Wall -Wextra -pedantic`：打开更严格的警告，便于发现潜在问题。
- `src\main.cpp`：项目唯一 C++ 源文件。
- `-o snlc.exe`：输出可执行文件。

## 5. 构建后快速检查

```bat
snlc.exe all tests\valid\basic.snl
```

成功时应看到各阶段输出，并在 `output\` 下生成 `basic.*` 文件。

运行生成的 MIPS：

```bat
java -jar "Mars for Compile 2022.jar" nc output\basic.asm
```

期望输出：

```text
11
```

## 6. 严格验证

推荐每次改代码或文档中描述实现能力后运行：

```bat
scripts\validate_all.bat
```

脚本会检查：

- 所有合法样例 `snlc.exe all` 成功。
- MARS 输出与期望一致。
- 词法错误样例在 `lex` 阶段失败。
- 语法错误样例在 `parse-rd` 阶段失败。
- 语义错误样例在 `sema` 阶段失败。
- 错误输入执行 `mips` 时会返回失败，后端被跳过。

脚本最终输出 `ALL VALIDATION PASSED` 表示验证通过。

## 7. 常见问题

### 7.1 找不到 g++

现象：

```text
'g++' is not recognized as an internal or external command
```

处理：

- 安装 MinGW-w64。
- 把 `g++.exe` 所在目录加入 `PATH`。
- 重新打开命令行窗口。

### 7.2 CMake 构建失败但 g++ 可用

可以直接执行：

```bat
g++ -std=c++17 -O2 src\main.cpp -o snlc.exe
```

或临时移除 `PATH` 中的 CMake，让 `build.bat` 走回退路径。

### 7.3 MARS 无法运行

检查 Java：

```bat
java -version
```

如果 Java 正常，再执行：

```bat
java -jar "Mars for Compile 2022.jar"
```

如果 GUI 能打开但命令行运行失败，确认 `.asm` 文件已经由 `snlc.exe mips ...` 生成。

### 7.4 中文显示乱码

源码和文档按 UTF-8 保存。若 Windows 控制台显示乱码，可以尝试：

```bat
chcp 65001
```

或直接查看 `output\*.txt`、`output\*.md` 文件内容。

## 8. 清理构建产物

可手动删除：

```bat
rmdir /S /Q build
del snlc.exe
```

`output\` 是运行结果目录，可以删除后重新运行 `snlc.exe all ...` 或 `scripts\validate_all.bat` 生成。

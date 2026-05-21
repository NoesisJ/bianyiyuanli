@echo off
setlocal
if not exist snlc.exe call build.bat
echo === valid samples ===
for %%f in (tests\valid\*.snl) do (
  echo [all] %%f
  snlc.exe all "%%f"
)
echo === lexical error samples ===
for %%f in (tests\lex_errors\*.snl) do (
  echo [lex] %%f
  snlc.exe lex "%%f"
)
echo === syntax error samples ===
for %%f in (tests\syntax_errors\*.snl) do (
  echo [parse-rd] %%f
  snlc.exe parse-rd "%%f"
)
echo === semantic error samples ===
for %%f in (tests\semantic_errors\*.snl) do (
  echo [sema] %%f
  snlc.exe sema "%%f"
)
echo Done. See output\ for generated reports.
echo For strict MARS and error-gating validation, run scripts\validate_all.bat
endlocal

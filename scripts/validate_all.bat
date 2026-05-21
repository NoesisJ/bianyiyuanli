@echo off
setlocal EnableDelayedExpansion
if not exist snlc.exe call build.bat

set FAIL=0

call :run_snl tests\valid\basic.snl basic
call :run_snl tests\valid\char_extension.snl char_extension
call :run_snl tests\valid\array_lower_bound.snl array_lower_bound
call :run_snl tests\valid\scope_shadow.snl scope_shadow
call :run_snl tests\valid\structures.snl structures
call :run_snl tests\valid\procedure_recursive.snl procedure_recursive
call :run_snl tests\valid\var_nested.snl var_nested

call :mars output\basic.asm "11"
call :mars output\char_extension.asm "65"
call :mars output\array_lower_bound.asm "6"
call :mars output\scope_shadow.asm "2 1"
call :mars output\structures.asm "12"
call :mars output\procedure_recursive.asm "120"
call :mars output\var_nested.asm "7"

call :mars_stdin output\io.asm "5" "6"

for %%f in (tests\lex_errors\*.snl) do call :expect_fail lex "%%f"
for %%f in (tests\syntax_errors\*.snl) do call :expect_fail parse-rd "%%f"
for %%f in (tests\semantic_errors\*.snl) do call :expect_fail sema "%%f"

for %%f in (tests\semantic_errors\*.snl tests\syntax_errors\*.snl tests\lex_errors\*.snl) do (
  snlc.exe mips "%%f" >nul 2>nul
  if !errorlevel! EQU 0 (
    echo [FAIL] mips should skip erroneous input: %%f
    set FAIL=1
  ) else (
    echo [OK] backend skipped erroneous input: %%f
  )
)

if "%FAIL%"=="0" (
  echo ALL VALIDATION PASSED
) else (
  echo VALIDATION FAILED
)
exit /b %FAIL%

:run_snl
snlc.exe all %1 >nul
if errorlevel 1 (
  echo [FAIL] snlc all %1
  set FAIL=1
) else (
  echo [OK] snlc all %1
)
exit /b 0

:expect_fail
snlc.exe %1 %2 >nul 2>nul
if errorlevel 1 (
  echo [OK] %1 reports error for %2
) else (
  echo [FAIL] %1 should report error for %2
  set FAIL=1
)
exit /b 0

:mars
for /f "usebackq delims=" %%o in (`java -jar "Mars for Compile 2022.jar" nc %1`) do (
  set OUT=!OUT! %%o
)
set OUT=!OUT:~1!
if "!OUT!"=="%~2" (
  echo [OK] MARS %1 = %~2
) else (
  echo [FAIL] MARS %1 expected "%~2" got "!OUT!"
  set FAIL=1
)
set OUT=
exit /b 0

:mars_stdin
for /f "usebackq delims=" %%o in (`echo %~2 ^| java -jar "Mars for Compile 2022.jar" nc %1`) do (
  set OUT=!OUT! %%o
)
set OUT=!OUT:~1!
if "!OUT!"=="%~3" (
  echo [OK] MARS %1 with stdin %~2 = %~3
) else (
  echo [FAIL] MARS %1 expected "%~3" got "!OUT!"
  set FAIL=1
)
set OUT=
exit /b 0

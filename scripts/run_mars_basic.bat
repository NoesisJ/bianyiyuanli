@echo off
setlocal
if not exist snlc.exe call build.bat
snlc.exe mips tests\valid\basic.snl
java -jar "Mars for Compile 2022.jar" nc output\basic.asm
endlocal

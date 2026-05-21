@echo off
setlocal
if not exist build mkdir build
where cmake >nul 2>nul
if %errorlevel%==0 (
  cmake -S . -B build
  cmake --build build --config Release
  if exist build\Release\snlc.exe copy /Y build\Release\snlc.exe snlc.exe >nul
  if exist build\snlc.exe copy /Y build\snlc.exe snlc.exe >nul
) else (
  echo CMake not found, fallback to g++.
  g++ -std=c++17 -O2 src\main.cpp -o snlc.exe
)
echo Build finished. Run: snlc.exe all tests\valid\basic.snl
endlocal

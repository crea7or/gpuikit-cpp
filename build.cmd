@echo off
setlocal
call "%~dp0scripts\dev-shell.cmd" || exit /b 1
if not "%1"=="" goto custom
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DTAFFY_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build --parallel 1 || exit /b 1
ctest --test-dir build --output-on-failure
exit /b %errorlevel%
:custom
%*

@echo off
rem Call from build.cmd or run a command directly for an installed consumer.
set "CMAKE_BUILD_PARALLEL_LEVEL=1"
set "CTEST_PARALLEL_LEVEL=1"
if defined VSINSTALLDIR if /I "%VSCMD_ARG_TGT_ARCH%"=="x64" goto tools
set "locator=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%locator%" goto missing
set "kit_vs="
for /f "usebackq delims=" %%i in (`"%locator%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "kit_vs=%%i"
if not defined kit_vs goto missing
call "%kit_vs%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
:tools
set "PATH=%VSINSTALLDIR%\VC\Tools\Llvm\x64\bin;%VSINSTALLDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VSINSTALLDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
if "%~1"=="" exit /b 0
%*
exit /b %errorlevel%
:missing
echo Install Visual Studio C++ x64 build tools or use the x64 developer prompt. 1>&2
exit /b 1

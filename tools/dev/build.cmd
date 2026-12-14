@echo off
rem Configure and build with MSVC x86 from any shell.  tools\dev\build.cmd [preset] [target]
rem Presets: msvc-x86-debug (default), msvc-x86-release.
setlocal
set PRESET=%1
if "%PRESET%"=="" set PRESET=msvc-x86-debug
set VSWHERE="%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`%VSWHERE% -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VSROOT=%%i
if "%VSROOT%"=="" (echo Visual Studio with the C++ tools was not found & exit /b 1)
call "%VSROOT%\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
rem Several builds often run side by side on one machine (one per worktree): keep each one modest
rem unless the caller asks for more.
if "%CMAKE_BUILD_PARALLEL_LEVEL%"=="" set CMAKE_BUILD_PARALLEL_LEVEL=4
cd /d "%~dp0..\.."
if not exist build\%PRESET%\build.ninja (cmake --preset %PRESET% || exit /b 1)
if "%2"=="" (cmake --build --preset %PRESET%) else (cmake --build --preset %PRESET% --target %2)
exit /b %ERRORLEVEL%

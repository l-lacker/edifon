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
rem All MSVC compilers of one user share one mspdbsrv.exe unless told otherwise. A dozen builds side by side made it
rem grow to 4 GB and fail with C2471 and LNK1318, so each build tree gets a server of its own, named after its path.
set PDBKEY=%~dp0%PRESET%
set PDBKEY=%PDBKEY:\=_%
set PDBKEY=%PDBKEY::=_%
set PDBKEY=%PDBKEY: =_%
set PDBKEY=%PDBKEY:.=_%
set _MSPDBSRV_ENDPOINT_=edifon_%PDBKEY%
cd /d "%~dp0..\.."
if not exist build\%PRESET%\build.ninja (cmake --preset %PRESET% || exit /b 1)
if "%2"=="" (cmake --build --preset %PRESET%) else (cmake --build --preset %PRESET% --target %2)
exit /b %ERRORLEVEL%

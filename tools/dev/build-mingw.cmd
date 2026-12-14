@echo off
rem Configure and build the XP-capable MinGW build from any shell.  tools\dev\build-mingw.cmd [preset] [target]
rem Presets: mingw-i686-release (default, the build that ships), mingw-i686-sse2 (the same with SSE2, a check build).
rem The toolchain comes from EDIFON_MINGW_ROOT, or from its default place under D:\GitHub\edifon-ref\toolchains.
setlocal
set PRESET=%1
if "%PRESET%"=="" set PRESET=mingw-i686-release
if "%EDIFON_MINGW_ROOT%"=="" set EDIFON_MINGW_ROOT=D:\GitHub\edifon-ref\toolchains\mingw-builds-16.2.0-posix-msvcrt\mingw32
if not exist "%EDIFON_MINGW_ROOT%\bin\g++.exe" goto notoolchain
rem cmake and ninja from PATH, else the copies that come with Visual Studio (no compiler environment is set up)
where cmake >nul 2>nul || call :vstools
where ninja >nul 2>nul || call :vstools
where cmake >nul 2>nul || (echo CMake was not found on PATH or in Visual Studio. Install CMake or add it to PATH. & exit /b 1)
where ninja >nul 2>nul || (echo Ninja was not found on PATH or in Visual Studio. Install Ninja or add it to PATH. & exit /b 1)
rem Several builds often run side by side on one machine (one per worktree): keep each one modest
rem unless the caller asks for more.
if "%CMAKE_BUILD_PARALLEL_LEVEL%"=="" set CMAKE_BUILD_PARALLEL_LEVEL=4
cd /d "%~dp0..\.."
if not exist build\%PRESET%\build.ninja (cmake --preset %PRESET% || exit /b 1)
if "%2"=="" (cmake --build --preset %PRESET%) else (cmake --build --preset %PRESET% --target %2)
exit /b %ERRORLEVEL%

:notoolchain
echo The MinGW-w64 i686 toolchain was not found: there is no
echo   %EDIFON_MINGW_ROOT%\bin\g++.exe
echo Download and unpack it as docs\dev\toolchain.md describes ("Getting the toolchain"), or set
echo EDIFON_MINGW_ROOT to the folder that holds bin\g++.exe.
exit /b 1

:vstools
set VSWHERE="%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist %VSWHERE% exit /b 0
for /f "usebackq tokens=*" %%i in (`%VSWHERE% -latest -products * -property installationPath`) do set VSROOT=%%i
if "%VSROOT%"=="" exit /b 0
set "PATH=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
exit /b 0

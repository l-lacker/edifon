@echo off
rem Configure and build with MSVC x86 from any shell.  tools\dev\build.cmd [preset] [target]
rem Presets: msvc-x86-debug (default), msvc-x86-release.
setlocal enabledelayedexpansion
set PRESET=%1
if "%PRESET%"=="" set PRESET=msvc-x86-debug
cd /d "%~dp0..\.."
set VSWHERE="%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
rem The programs are 32-bit. On a 64-bit Windows they are compiled by the 64-bit hosted compiler for x86
rem (Hostx64\x86): it is faster, its PDB server is not held to 4 GB, and it was the one left whole when an update
rem of Visual Studio could not replace files of the 32-bit hosted one that our own builds were using.
set VCARCH=x86
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set VCARCH=amd64_x86
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set VCARCH=amd64_x86
rem A build tree belongs to the Visual Studio that configured it: its compiler's path is in the cache, and objects
rem made with one toolset do not link against the libraries of another. So an existing tree is built with the
rem Visual Studio it names, not with whichever is "latest" today. (While Windows was updating Visual Studio 2022,
rem "latest" was an older Build Tools installation, and every link failed with unresolved ___std_* symbols.)
set VSROOT=
set CACHED_CL=
if exist "build\%PRESET%\CMakeCache.txt" for /f "tokens=1,* delims==" %%a in ('findstr /b /c:"CMAKE_CXX_COMPILER:" "build\%PRESET%\CMakeCache.txt"') do set CACHED_CL=%%b
if "%CACHED_CL%"=="" goto newtree
set CACHED_ROOT=%CACHED_CL:/VC/Tools/MSVC/=^|%
for /f "tokens=1 delims=|" %%r in ("%CACHED_ROOT%") do set VSROOT=%%r
set VSROOT=%VSROOT:/=\%
goto check
:newtree
rem A new tree: Visual Studio 2022 or later if there is one, also one that only waits for a restart; else the latest.
for /f "usebackq tokens=*" %%i in (`"!VSWHERE! -all -latest -version [17.0, -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath"`) do set VSROOT=%%i
if "%VSROOT%"=="" for /f "usebackq tokens=*" %%i in (`"!VSWHERE! -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath"`) do set VSROOT=%%i
if "%VSROOT%"=="" (echo Visual Studio with the C++ tools was not found & exit /b 1)
:check
rem Ready means complete, or complete but for a restart of the computer. An installation in the middle of an update
rem or a repair is neither.
rem (The command has two quoted parts, so it is quoted once more as a whole: cmd strips the outer pair. And the
rem variables are expanded late, because the parentheses of "Program Files (x86)" would end the list otherwise.)
set VSCOMPLETE=0
set VSREBOOT=0
for /f "usebackq tokens=*" %%i in (`"!VSWHERE! -path "!VSROOT!" -property isComplete"`) do set VSCOMPLETE=%%i
for /f "usebackq tokens=*" %%i in (`"!VSWHERE! -path "!VSROOT!" -property isRebootRequired"`) do set VSREBOOT=%%i
if "%VSCOMPLETE%"=="1" goto have
if not exist "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" goto notready
if not "%VSREBOOT%"=="1" goto notready
echo Note: Visual Studio at %VSROOT% waits for a restart of the computer to finish an update; building with it.
goto have
:notready
echo The Visual Studio of this build tree is not ready: %VSROOT%
echo It is being installed, updated or repaired, or it is gone. Not building: wait until it is ready,
echo or delete build\%PRESET% to configure the tree anew with another Visual Studio.
exit /b 1
:have
rem A tree that was configured for the 32-bit hosted compiler is configured again for the 64-bit hosted one: the
rem cache names the compiler by its path. Its objects are compiled again once; the programs do not change.
rem (A new tree has no compiler in its cache, and cmd cannot read a line that replaces text in an empty variable.)
if "%CACHED_CL%"=="" goto hosted
if "%VCARCH%"=="amd64_x86" if not "%CACHED_CL:/Hostx86/=%"=="%CACHED_CL%" (
  echo Note: build\%PRESET% was configured for the 32-bit hosted compiler; configuring it again for the 64-bit hosted one.
  del /q "build\%PRESET%\CMakeCache.txt" "build\%PRESET%\build.ninja" 2>nul
  if exist "build\%PRESET%\CMakeFiles" rmdir /s /q "build\%PRESET%\CMakeFiles"
  set CACHED_CL=
)
:hosted
call "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" %VCARCH% >nul || exit /b 1
rem Several builds often run side by side on one machine (one per worktree): keep each one modest
rem unless the caller asks for more.
if "%CMAKE_BUILD_PARALLEL_LEVEL%"=="" set CMAKE_BUILD_PARALLEL_LEVEL=4
rem All MSVC compilers of one user share one mspdbsrv.exe unless told otherwise. A dozen builds side by side made it
rem grow to 4 GB and fail with C2471 and LNK1318, so each build tree gets a server of its own, named after its path.
rem The server must also be of the compiler's own build: after an update of Visual Studio an old server that is
rem still running answers the new compiler with C1902. So the compiler's file time is part of the name.
set PDBSTAMP=
for /f "usebackq tokens=*" %%c in (`where cl 2^>nul`) do if "!PDBSTAMP!"=="" for %%f in ("%%c") do set PDBSTAMP=%%~tf
set PDBKEY=%~dp0%PRESET%_%PDBSTAMP%
set PDBKEY=%PDBKEY:\=_%
set PDBKEY=%PDBKEY:/=_%
set PDBKEY=%PDBKEY::=_%
set PDBKEY=%PDBKEY: =_%
set PDBKEY=%PDBKEY:.=_%
set _MSPDBSRV_ENDPOINT_=edifon_%PDBKEY%
if not exist build\%PRESET%\build.ninja (cmake --preset %PRESET% || exit /b 1)
if "%2"=="" (cmake --build --preset %PRESET%) else (cmake --build --preset %PRESET% --target %2)
exit /b %ERRORLEVEL%

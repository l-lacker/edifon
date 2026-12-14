@echo off
rem Configure and build with MSVC x86 from any shell.  tools\dev\build.cmd [preset] [target]
rem Presets: msvc-x86-debug (default), msvc-x86-release.
setlocal
set PRESET=%1
if "%PRESET%"=="" set PRESET=msvc-x86-debug
cd /d "%~dp0..\.."
set VSWHERE="%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
rem A build tree belongs to the Visual Studio that configured it: its compiler's path is in the cache, and objects
rem made with one toolset do not link against the libraries of another. So an existing tree is built with the
rem Visual Studio it names, not with whichever is "latest" today. (While Visual Studio 2022 was being updated,
rem "latest" was an older Build Tools installation for an hour, and every link failed with unresolved ___std_*
rem symbols.) Only a new tree takes the latest.
set VSROOT=
set CACHED_CL=
if exist "build\%PRESET%\CMakeCache.txt" (
  for /f "tokens=1,* delims==" %%a in ('findstr /b /c:"CMAKE_CXX_COMPILER:" "build\%PRESET%\CMakeCache.txt"') do set CACHED_CL=%%b
)
if not "%CACHED_CL%"=="" (
  set CACHED_ROOT=%CACHED_CL:/VC/Tools/MSVC/=^|%
)
if not "%CACHED_CL%"=="" (
  for /f "tokens=1 delims=|" %%r in ("%CACHED_ROOT%") do set VSROOT=%%r
)
if not "%VSROOT%"=="" set VSROOT=%VSROOT:/=\%
if not "%VSROOT%"=="" (
  rem vswhere lists only installations that are complete: one that is being updated or repaired is left out
  %VSWHERE% -products * -property installationPath | findstr /i /x /c:"%VSROOT%" >nul
  if errorlevel 1 (
    echo The Visual Studio this build tree was made with is not ready: %VSROOT%
    echo It is being installed, updated or repaired, or it is gone. Not building: wait until it is ready,
    echo or delete build\%PRESET% to configure the tree anew with another Visual Studio.
    exit /b 1
  )
)
if "%VSROOT%"=="" (
  for /f "usebackq tokens=*" %%i in (`%VSWHERE% -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VSROOT=%%i
)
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
if not exist build\%PRESET%\build.ninja (cmake --preset %PRESET% || exit /b 1)
if "%2"=="" (cmake --build --preset %PRESET%) else (cmake --build --preset %PRESET% --target %2)
exit /b %ERRORLEVEL%

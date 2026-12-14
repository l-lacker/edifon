@echo off
rem Build, test, audit and package the XP-capable build.  tools\dev\package.cmd
rem Result: dist\Edifon-<version>\ and dist\Edifon-<version>.zip. Engines come from EDIFON_ENGINES_DIR
rem (default D:\GitHub\edifon-ref\engines) as listed in tools\engines.manifest; see docs\dev\building.md.
setlocal
cd /d "%~dp0..\.."
call tools\dev\build-mingw.cmd mingw-i686-release || (echo The build failed; nothing was packaged. & exit /b 1)
where ctest >nul 2>nul || call :vstools
where ctest >nul 2>nul || (echo ctest was not found on PATH or in Visual Studio. & exit /b 1)
ctest --preset mingw-i686-release --output-on-failure || (echo The tests failed; nothing was packaged. & exit /b 1)
set PY=%EDIFON_PYTHON%
if "%PY%"=="" if exist "D:\GitHub\edifon-ref\tools\venv\Scripts\python.exe" set PY=D:\GitHub\edifon-ref\tools\venv\Scripts\python.exe
if "%PY%"=="" for /f "usebackq tokens=*" %%i in (`where python 2^>nul`) do if not defined PY set PY=%%i
if "%PY%"=="" (echo Python 3 was not found: set EDIFON_PYTHON to a python.exe that has pefile. & exit /b 1)
"%PY%" -I tools\dev\package.py --build-dir build\mingw-i686-release
exit /b %ERRORLEVEL%

:vstools
set VSWHERE="%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist %VSWHERE% exit /b 0
for /f "usebackq tokens=*" %%i in (`%VSWHERE% -latest -products * -property installationPath`) do set VSROOT=%%i
if "%VSROOT%"=="" exit /b 0
set "PATH=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
exit /b 0

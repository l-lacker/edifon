@echo off
rem Runs every interface script of tests\ui-scripts against one build, hidden, one line per script.
rem   tools\dev\ui-scripts.cmd [build folder] [--only <folder>[/<script>]] [--timeout <s>]
rem The build folder is build\msvc-x86-debug unless given (build\mingw-i686-release for MinGW). See tools\dev\ui_scripts.py.
setlocal
cd /d "%~dp0..\.."
set PY=%EDIFON_PYTHON%
if "%PY%"=="" if exist "D:\GitHub\edifon-ref\tools\venv\Scripts\python.exe" set PY=D:\GitHub\edifon-ref\tools\venv\Scripts\python.exe
if "%PY%"=="" for /f "usebackq tokens=*" %%i in (`where python 2^>nul`) do if not defined PY set PY=%%i
if "%PY%"=="" (echo Python 3 was not found: set EDIFON_PYTHON. & exit /b 1)
"%PY%" -I tools\dev\ui_scripts.py %*
exit /b %ERRORLEVEL%

@echo off
rem The check before a release: builds msvc-x86-debug and mingw-i686-release, runs both test programs and the
rem compatibility audit, and prints one line per step with PASS, FAIL or SKIP and its time.  tools\dev\check-all.cmd
rem Logs: build\check-all\<step>.log. Needs Python 3 (EDIFON_PYTHON, the edifon-ref venv, or python on PATH).
setlocal
cd /d "%~dp0..\.."
set PY=%EDIFON_PYTHON%
if "%PY%"=="" if exist "D:\GitHub\edifon-ref\tools\venv\Scripts\python.exe" set PY=D:\GitHub\edifon-ref\tools\venv\Scripts\python.exe
if "%PY%"=="" for /f "usebackq tokens=*" %%i in (`where python 2^>nul`) do if not defined PY set PY=%%i
if "%PY%"=="" (echo Python 3 was not found: set EDIFON_PYTHON to a python.exe that has pefile. & exit /b 1)
"%PY%" -I tools\dev\check_all.py
exit /b %ERRORLEVEL%

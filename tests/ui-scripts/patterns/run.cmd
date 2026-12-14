@echo off
rem Runs one of the pattern scripts, hidden, and leaves its pictures in build\ui-shots\patterns.
rem   run.cmd <script> [theme] [scale] [lang] [new]    the click positions are for a 1280x800 window
rem The tune is the dialog's demo (EDIFON_PATTERNIZE_DEMO=1: an imported tune of one pattern with the form intro, A, A,
rem B, A, ending); a fifth argument "new" starts with an empty tune instead.
setlocal
cd /d "%~dp0\..\..\.."
set THEME=%2
if "%THEME%"=="" set THEME=slate
set SCALE=%3
if "%SCALE%"=="" set SCALE=1
set LANGUAGE=%4
if "%LANGUAGE%"=="" set LANGUAGE=en
if not exist build\ui-shots\patterns mkdir build\ui-shots\patterns
set START=--demo
set EDIFON_PATTERNIZE_DEMO=1
if "%5"=="new" set START=--new
if "%5"=="new" set EDIFON_PATTERNIZE_DEMO=
build\msvc-x86-debug\bin\edifon.exe --hidden --size 1280x800 --scale %SCALE% --theme %THEME% --lang %LANGUAGE% %START% --script tests\ui-scripts\patterns\%1

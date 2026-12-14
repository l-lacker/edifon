@echo off
rem Runs one of the rack3 scripts, hidden, and leaves its pictures in build\ui-shots\rack3.
rem   run.cmd <script> [theme] [scale] [lang]    the click positions are for a 1280x800 window at scale 1
setlocal
cd /d "%~dp0\..\..\.."
set THEME=%2
if "%THEME%"=="" set THEME=slate
set SCALE=%3
if "%SCALE%"=="" set SCALE=1
set LANGUAGE=%4
if "%LANGUAGE%"=="" set LANGUAGE=en
if not exist build\ui-shots\rack3 mkdir build\ui-shots\rack3
set EDIFON_PATTERNIZE_DEMO=1
build\msvc-x86-debug\bin\edifon.exe --hidden --size 1280x800 --scale %SCALE% --theme %THEME% --lang %LANGUAGE% --demo --script tests\ui-scripts\rack3\%1

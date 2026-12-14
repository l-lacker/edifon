@echo off
rem Pictures of the start page with recovery copies, hidden. The copies are invented by the development switch
rem EDIFON_RECOVERY_DEMO (no file is read or written). Leaves the pictures in build\ui-shots\recovery.
rem   run.cmd [theme] [scale] [lang]
setlocal
cd /d "%~dp0\..\..\.."
set THEME=%1
if "%THEME%"=="" set THEME=slate
set SCALE=%2
if "%SCALE%"=="" set SCALE=1
set LANGUAGE=%3
if "%LANGUAGE%"=="" set LANGUAGE=en
if not exist build\ui-shots\recovery mkdir build\ui-shots\recovery
set EXE=build\msvc-x86-debug\bin\edifon.exe
set EDIFON_RECOVERY_DEMO=1
%EXE% --hidden --size 1400x860 --scale %SCALE% --theme %THEME% --lang %LANGUAGE% --script tests\ui-scripts\recovery\start.txt
%EXE% --hidden --size 1400x860 --scale %SCALE% --theme %THEME% --lang %LANGUAGE% --script tests\ui-scripts\recovery\confirm.txt

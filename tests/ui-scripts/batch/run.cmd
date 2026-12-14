@echo off
rem Runs the scripts of the "Convert many files" window, hidden, and leaves the pictures in build\ui-shots\batch.
rem   run.cmd <folder with a few .mid files> [theme] [scale] [lang]
rem The click positions are for scale 1, the English menu and a 1400x860 window. The run script writes .edifon files
rem beside the originals: use a scratch folder. EDIFON_BATCH_FILES keeps the window from touching the real last recipe.
setlocal
cd /d "%~dp0\..\..\.."
if "%1"=="" (echo usage: run.cmd ^<folder with .mid files^> [theme] [scale] [lang] & exit /b 2)
set THEME=%2
if "%THEME%"=="" set THEME=slate
set SCALE=%3
if "%SCALE%"=="" set SCALE=1
set LANGUAGE=%4
if "%LANGUAGE%"=="" set LANGUAGE=en
if not exist build\ui-shots\batch mkdir build\ui-shots\batch
set EXE=build\msvc-x86-debug\bin\edifon.exe
set COMMON=--hidden --size 1400x860 --scale %SCALE% --theme %THEME% --lang %LANGUAGE% --demo
set EDIFON_BATCH_FILES=-
%EXE% %COMMON% --script tests\ui-scripts\batch\empty.txt
set EDIFON_BATCH_FILES=%1
for %%s in (steps trial run) do %EXE% %COMMON% --script tests\ui-scripts\batch\%%s.txt

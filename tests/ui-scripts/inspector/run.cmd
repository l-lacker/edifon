@echo off
rem Runs the Inspector scripts, hidden, and leaves the pictures in build\ui-shots\inspector.
rem   run.cmd [theme] [scale]       the click positions are for scale 1 and a 1600x1000 window
rem EDIFON_CORPUS_DIR names the folder of the demo ringtones; the default is the one in the reference material.
setlocal enabledelayedexpansion
cd /d "%~dp0\..\..\.."
set THEME=%1
if "%THEME%"=="" set THEME=slate
set SCALE=%2
if "%SCALE%"=="" set SCALE=1
set CORPUS=%EDIFON_CORPUS_DIR%
if "%CORPUS%"=="" set CORPUS=D:\GitHub\mmf_web_player\Yamaha SMAF demo ringtones
if not exist build\ui-shots\inspector mkdir build\ui-shots\inspector
if not exist build\msvc-x86-debug\bin\edifon.ini type nul > build\msvc-x86-debug\bin\edifon.ini
set EXE=build\msvc-x86-debug\bin\edifon.exe
set COMMON=--hidden --size 1600x1000 --scale %SCALE% --theme %THEME% --demo
set EDIFON_INSPECT=
%EXE% %COMMON% --script tests\ui-scripts\inspector\empty.txt
set EDIFON_INSPECT=%CORPUS%\StreamStreeeo.mmf
%EXE% %COMMON% --script tests\ui-scripts\inspector\tree.txt
set EDIFON_INSPECT=%CORPUS%\Software\VLF-MA2\China1.mmf
%EXE% %COMMON% --script tests\ui-scripts\inspector\hex.txt
set EDIFON_INSPECT=%CORPUS%\MA-3 middleware test audio\smaf\error\File\Er_Crc.mmf
%EXE% %COMMON% --script tests\ui-scripts\inspector\findings.txt

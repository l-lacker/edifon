@echo off
rem Runs every browser script, hidden, and leaves the pictures in build\ui-shots\browser.
rem   run.cmd [theme] [scale]       for example: run.cmd silver 1.5   (the click positions are for scale 1)
setlocal
cd /d "%~dp0\..\..\.."
set THEME=%1
if "%THEME%"=="" set THEME=slate
set SCALE=%2
if "%SCALE%"=="" set SCALE=1
set FX=%TEMP%\edifon-browser-fixture
if not exist "%FX%" call "%~dp0make-fixture.cmd"
if not exist build\ui-shots\browser mkdir build\ui-shots\browser
rem a portable settings file beside the program, so that opening a file does not touch the real one
if not exist build\msvc-x86-debug\bin\edifon.ini type nul > build\msvc-x86-debug\bin\edifon.ini
set EXE=build\msvc-x86-debug\bin\edifon.exe
set COMMON=--hidden --size 1280x800 --scale %SCALE% --theme %THEME% --demo
rem no folder at all: the empty state
set EDIFON_BROWSER_FOLDERS=
%EXE% %COMMON% --script tests\ui-scripts\browser\empty.txt
set EDIFON_BROWSER_FOLDERS=%FX%\Ringtones^|%FX%\MIDI
for %%s in (tree menu search keys open drag) do %EXE% %COMMON% --script tests\ui-scripts\browser\%%s.txt
set EDIFON_BROWSER_FOLDERS=%FX%\Ringtones^|%FX%\MIDI^|%FX%\Missing^|%FX%\Empty
%EXE% %COMMON% --script tests\ui-scripts\browser\all-files.txt
rem the corpus of 1400 files, if it is there
set EDIFON_BROWSER_FOLDERS=D:\GitHub\mmf_web_player\Yamaha SMAF demo ringtones
if exist "%EDIFON_BROWSER_FOLDERS%" %EXE% %COMMON% --script tests\ui-scripts\browser\corpus.txt

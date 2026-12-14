@echo off
rem Runs the Inspector scripts, hidden, and leaves the pictures in build\ui-shots\inspector.
rem   run.cmd [theme] [scale] [lang]    the click positions are for scale 1 and a 1600x1000 window
rem EDIFON_CORPUS_DIR names the folder of the demo ringtones; the default is the one in the reference material.
rem EDIFON_INSPECT opens the window on a file; EDIFON_INSPECT2 is the second file of a comparison.
setlocal
cd /d "%~dp0\..\..\.."
set THEME=%1
if "%THEME%"=="" set THEME=slate
set SCALE=%2
if "%SCALE%"=="" set SCALE=1
set LANGUAGE=%3
if "%LANGUAGE%"=="" set LANGUAGE=en
set CORPUS=%EDIFON_CORPUS_DIR%
if "%CORPUS%"=="" set CORPUS=D:\GitHub\mmf_web_player\Yamaha SMAF demo ringtones
if not exist build\ui-shots\inspector mkdir build\ui-shots\inspector
if not exist build\msvc-x86-debug\bin\edifon.ini type nul > build\msvc-x86-debug\bin\edifon.ini
set EXE=build\msvc-x86-debug\bin\edifon.exe
set COMMON=--hidden --size 1600x1000 --scale %SCALE% --theme %THEME% --lang %LANGUAGE%
set S=tests\ui-scripts\inspector
set EDIFON_INSPECT=
set EDIFON_INSPECT2=
%EXE% %COMMON% --demo --script %S%\empty.txt
rem the start page: no tune, the Browser and the Inspector float over it
%EXE% %COMMON% --script %S%\start.txt
set EDIFON_INSPECT=%CORPUS%\StreamStreeeo.mmf
%EXE% %COMMON% --demo --script %S%\tree.txt
set EDIFON_INSPECT=%CORPUS%\SCAS\AccidentCafe-Q-UTF8EN.mmf
%EXE% %COMMON% --demo --script %S%\graphics.txt
set EDIFON_INSPECT=%CORPUS%\Dave Bristow\TheWholeEnchilada.mmf
%EXE% %COMMON% --demo --script %S%\voices.txt
%EXE% %COMMON% --demo --script %S%\hv.txt
set EDIFON_INSPECT=%CORPUS%\MA-3 middleware test audio\smaf_phrase\default\func\devoice.spf
%EXE% %COMMON% --demo --script %S%\phrase.txt
rem the same kind of song written for two chips
set EDIFON_INSPECT=%CORPUS%\Software\VLF-MA2\Classic1.mmf
set EDIFON_INSPECT2=%CORPUS%\Software\VLF-MA3\Classic_MA3.mmf
%EXE% %COMMON% --demo --script %S%\compare.txt

@echo off
rem Walks the five roads of a beginner with a picture at every step. Hidden always; no sound (the null device).
rem   run.cmd <scratch folder> [lang] [scale]
rem The scratch folder gets out\ (pictures) and the files the roads write; delete it afterwards.
rem Needs the corpus: the SMAF Sound Decorator sample BluesyPosition.mid / EarnestLight.mid (D:\GitHub\edifon-ref\installed) and
rem D:\GitHub\mmf_web_player\Yamaha SMAF demo ringtones\GuitarMan.mmf and .mp3. Click positions are for 1280x800 at scale 1.
setlocal
set SCR=%~1
if "%SCR%"=="" (echo usage: run.cmd ^<scratch folder^> [lang] [scale] & exit /b 2)
set LANGARG=
if not "%~2"=="" set LANGARG=--lang %~2
set SCALE=%~3
if "%SCALE%"=="" set SCALE=1
cd /d "%~dp0\..\..\.."
set EXE=build\msvc-x86-debug\bin\edifon.exe
set SMF=D:\GitHub\edifon-ref\installed\SMAF Sound Decorator\SSD-MAC-121-e\SSD-MAC-121-e\SSD-MAC-121-e\Sample
set CORPUS=D:\GitHub\mmf_web_player\Yamaha SMAF demo ringtones
mkdir "%SCR%\out" "%SCR%\r1" "%SCR%\r2" "%SCR%\r3" "%SCR%\r4" "%SCR%\r5\in" 2>nul
copy /y "%CORPUS%\GuitarMan.mmf" "%SCR%\r2\" >nul
copy /y "%SMF%\MA-3_MA-5\SMF\BluesyPosition.mid" "%SCR%\r5\in\" >nul
copy /y "%SMF%\MA-2\SMF\EarnestLight.mid" "%SCR%\r5\in\" >nul
pushd "%SCR%"
set ROOT=%~dp0\..\..\..
rem road 1: write a tune, export it, open the file again
set EDIFON_EXPORT_FOLDER=%SCR%\r1
"%ROOT%\%EXE%" --hidden --size 1280x800 --scale %SCALE% %LANGARG% --script "%ROOT%\tests\ui-scripts\walks\road1.txt"
set EDIFON_EXPORT_FOLDER=
"%ROOT%\%EXE%" --hidden --size 1280x800 --scale %SCALE% %LANGARG% --script "%ROOT%\tests\ui-scripts\walks\open-given.txt" "%SCR%\r1\Untitled.mmf"
rem road 2: a corpus ringtone, one note moved, saved in place (compare with edifon-cli events before and after)
"%ROOT%\%EXE%" --hidden --size 1280x800 --scale %SCALE% %LANGARG% --script "%ROOT%\tests\ui-scripts\walks\road2.txt" "%SCR%\r2\GuitarMan.mmf"
rem road 3: a MIDI file into a ringtone, MA-2 (refused) and MA-3 (written)
set EDIFON_IMPORT_DEMO=%SMF%\MA-3_MA-5\SMF\BluesyPosition.mid
set EDIFON_EXPORT_FOLDER=%SCR%\r3
"%ROOT%\%EXE%" --hidden --size 1280x800 --scale %SCALE% %LANGARG% --script "%ROOT%\tests\ui-scripts\walks\road3.txt"
"%ROOT%\%EXE%" --hidden --size 1280x800 --scale %SCALE% %LANGARG% --script "%ROOT%\tests\ui-scripts\walks\road3b.txt"
set EDIFON_IMPORT_DEMO=
rem road 4: a ringtone from a sound
set EDIFON_SOUNDTUNE_DEMO=%CORPUS%\GuitarMan.mp3
set EDIFON_EXPORT_FOLDER=%SCR%\r4
"%ROOT%\%EXE%" --hidden --size 1280x800 --scale %SCALE% %LANGARG% --script "%ROOT%\tests\ui-scripts\walks\road4.txt"
set EDIFON_SOUNDTUNE_DEMO=
set EDIFON_EXPORT_FOLDER=
rem road 5: many files
set EDIFON_BATCH_FILES=%SCR%\r5\in
"%ROOT%\%EXE%" --hidden --size 1280x800 --scale %SCALE% %LANGARG% --script "%ROOT%\tests\ui-scripts\walks\road5.txt"
set EDIFON_BATCH_FILES=
popd
echo Pictures are in %SCR%\out

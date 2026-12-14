@echo off
rem Makes the folder tree the browser scripts expect, under %TEMP%\edifon-browser-fixture.
setlocal
set FX=%TEMP%\edifon-browser-fixture
rmdir /s /q "%FX%" 2>nul
mkdir "%FX%\Ringtones\Old\Archive" "%FX%\MIDI" "%FX%\Samples" "%FX%\Empty"
for %%f in (song1.mmf song2.mmf song10.mmf "A very long ringtone name that will not fit into the panel at all.mmf" notes.txt demo.edifon) do fsutil file createnew "%FX%\Ringtones\%%~f" 3000 >nul
for %%f in (old1.mmf old2.mid) do fsutil file createnew "%FX%\Ringtones\Old\%%f" 5000 >nul
fsutil file createnew "%FX%\Ringtones\Old\Archive\deep.mmf" 100 >nul
for %%f in (a.mid b.kar c.rmi) do fsutil file createnew "%FX%\MIDI\%%f" 2000 >nul
for %%f in (kick.wav snare.aif pad.vm5 phrase.spf) do fsutil file createnew "%FX%\Samples\%%f" 40000 >nul
echo %FX%

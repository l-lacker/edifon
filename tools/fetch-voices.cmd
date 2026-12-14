@echo off
rem Copies Yamaha's voice libraries into <bin>\voices\<library>\ for a build, flat and without duplicates.
rem
rem   tools\fetch-voices.cmd build\msvc-x86-debug\bin
rem
rem The libraries come from EDIFON_VOICES_SRC (default D:\GitHub\edifon-ref), where Yamaha's tools are unpacked
rem under yamaha\ and installed\. Nothing of Yamaha's goes into the repository; see docs\dev\voices.md.
setlocal
if "%~1"=="" (
  echo usage: tools\fetch-voices.cmd ^<build bin folder^>
  exit /b 2
)
set "BIN=%~1"
rem a trailing backslash would escape the closing quote for PowerShell
if "%BIN:~-1%"=="\" set "BIN=%BIN:~0,-1%"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0fetch-voices.ps1" -Bin "%BIN%"
exit /b %errorlevel%

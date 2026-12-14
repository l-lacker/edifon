@echo off
rem Puts Yamaha's emulator DLLs beside a build: the best usable pair of each engine found in a local copy of
rem Yamaha's tools (%EDIFON_ENGINES_SRC%, by default D:\GitHub\edifon-ref\engines) is copied into <bin folder>\engines
rem and checked by hash. The work is done by "edifon-cli engines --install" (src/engine/setup.h). Nothing of
rem Yamaha's is in the repository.
rem
rem   tools\fetch-engines.cmd build\msvc-x86-debug\bin
setlocal
if "%~1"=="" (
  echo usage: fetch-engines.cmd ^<bin folder^>
  exit /b 2
)
set "BIN=%~f1"
set "SRC=%EDIFON_ENGINES_SRC%"
if "%SRC%"=="" set "SRC=D:\GitHub\edifon-ref\engines"
if not exist "%SRC%\" (
  echo fetch-engines: the engines source folder "%SRC%" does not exist. Set EDIFON_ENGINES_SRC.
  exit /b 1
)
if not exist "%BIN%\edifon-cli.exe" (
  echo fetch-engines: "%BIN%\edifon-cli.exe" is not there. Build the folder first.
  exit /b 1
)
"%BIN%\edifon-cli.exe" engines --install "%SRC%" --to "%BIN%\engines"
exit /b %ERRORLEVEL%

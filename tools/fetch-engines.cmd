@echo off
rem Copies Yamaha's emulator DLLs named in tools\engines.manifest into <bin folder>\engines\ma5 and \ma7 and checks
rem their SHA-256. The DLLs come from a local copy of Yamaha's tools: %EDIFON_ENGINES_SRC%, by default
rem D:\GitHub\edifon-ref\engines. Nothing of Yamaha's is in the repository.
rem
rem   tools\fetch-engines.cmd build\msvc-x86-debug\bin
setlocal EnableExtensions EnableDelayedExpansion
if "%~1"=="" (
  echo usage: fetch-engines.cmd ^<bin folder^>
  exit /b 2
)
set "BIN=%~f1"
set "SRC=%EDIFON_ENGINES_SRC%"
if "%SRC%"=="" set "SRC=D:\GitHub\edifon-ref\engines"
set "MANIFEST=%~dp0engines.manifest"
if not exist "%SRC%\" (
  echo fetch-engines: the engines source folder "%SRC%" does not exist. Set EDIFON_ENGINES_SRC.
  exit /b 1
)
set FAILED=0
set COUNT=0
for /f "usebackq eol=# tokens=1-4" %%a in ("%MANIFEST%") do (
  set "ENGINE=%%a"
  set "FROM=%SRC%\%%b\%%c"
  set "TO=%BIN%\engines\%%a\%%c"
  set "WANT=%%d"
  if not exist "!FROM!" (
    echo fetch-engines: missing !FROM!
    set FAILED=1
  ) else (
    if not exist "%BIN%\engines\%%a\" mkdir "%BIN%\engines\%%a"
    copy /y "!FROM!" "!TO!" >nul
    call :hash "!TO!"
    if /i "!HASH!"=="!WANT!" (
      echo fetch-engines: %%a\%%c ok
      set /a COUNT+=1
    ) else (
      echo fetch-engines: %%a\%%c has SHA-256 !HASH!, the manifest wants !WANT!. Removed.
      del /q "!TO!"
      set FAILED=1
    )
  )
)
if %FAILED%==1 exit /b 1
echo fetch-engines: %COUNT% files in %BIN%\engines
exit /b 0

rem The second line of certutil's answer is the hash; older Windows put spaces between the bytes.
:hash
set "HASH="
for /f "skip=1 delims=" %%h in ('certutil -hashfile "%~1" SHA256') do (
  if not defined HASH set "HASH=%%h"
)
set "HASH=%HASH: =%"
exit /b 0

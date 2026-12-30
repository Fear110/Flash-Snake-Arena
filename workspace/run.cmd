@echo off
setlocal
cd /d "%~dp0"
chcp 65001 >nul
set PYTHONUTF8=1
if exist "..\tools\w64devkit\bin\g++.exe" set "PATH=%CD%\..\tools\w64devkit\bin;%PATH%"
if not defined ARENA_PYTHON set "ARENA_PYTHON=python"
if "%ARENA_PYTHON%"=="python" if exist "%USERPROFILE%\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe" set "ARENA_PYTHON=%USERPROFILE%\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe"
if "%~1"=="" (
  "%ARENA_PYTHON%" arena.py test
  if not errorlevel 1 start "" "replays\first.html"
  pause
  exit /b
)
"%ARENA_PYTHON%" arena.py %*
exit /b %errorlevel%

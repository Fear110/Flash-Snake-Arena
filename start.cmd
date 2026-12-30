@echo off
setlocal
if defined ARENA_PYTHON (
  "%ARENA_PYTHON%" -B -X utf8 "%~dp0start.py" %*
) else (
  where py >nul 2>nul
  if errorlevel 1 (
    python -B -X utf8 "%~dp0start.py" %*
  ) else (
    py -3 -B -X utf8 "%~dp0start.py" %*
  )
)
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" if "%~1"=="" pause
exit /b %RC%

@echo off
setlocal
cd /d "%~dp0"

where py >nul 2>nul
if %errorlevel%==0 (
  py -3 star03_flasher.py %*
  if not errorlevel 1 goto :done
)

where python >nul 2>nul
if %errorlevel%==0 (
  python star03_flasher.py %*
  if not errorlevel 1 goto :done
)

echo Python 3.8+ is required.
echo Install it from https://www.python.org/downloads/ and enable "Add Python to PATH".
echo.
pause
exit /b 1

:done
echo.
pause

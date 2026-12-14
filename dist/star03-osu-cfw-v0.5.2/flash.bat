@echo off
setlocal
cd /d "%~dp0"
set "PYTHONUTF8=1"
set "ENTRY=star03_flasher.py"
if "%~1"=="" set "ENTRY=hub.py"
py -3 -c "import sys;sys.exit(sys.version_info < (3,8))" >nul 2>&1
if not errorlevel 1 (
  py -3 "%ENTRY%" %*
  goto end
)
python -c "import sys;sys.exit(sys.version_info < (3,8))" >nul 2>&1
if not errorlevel 1 (
  python "%ENTRY%" %*
  goto end
)
echo Install Python 3.8 or later from python.org with Tcl/Tk and Add to PATH enabled.
pause
exit /b 1
:end
set "RESULT=%errorlevel%"
if not "%RESULT%"=="0" pause
exit /b %RESULT%

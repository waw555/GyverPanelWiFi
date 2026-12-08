@echo off
cd /d "%~dp0"
echo Installing GyverPanel Studio Arduino packages...
"%~dp0python\python.exe" "%~dp0setup_dependencies.py"
if errorlevel 1 (
  echo Installation failed. See "%~dp0dependencies.log"
  pause
  exit /b 1
)
echo Done.
pause

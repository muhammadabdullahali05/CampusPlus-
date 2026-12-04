@echo off
REM CampusPulse - start the web app on Windows (no installs needed)
cd /d "%~dp0"
set EXE=bin\CampusPulse.exe
if exist build\Release\CampusPulse.exe set EXE=build\Release\CampusPulse.exe
if exist build\CampusPulse.exe set EXE=build\CampusPulse.exe
if not exist %EXE% (echo CampusPulse.exe not found. Run build.bat first. & pause & exit /b 1)
start "" cmd /c "timeout /t 3 >nul & start http://127.0.0.1:5000"
%EXE% %*
pause

@echo off
REM One-time setup on your PC: Git repository, optional build + tests, then opens VS Code.
cd /d "%~dp0"
echo.
echo === CampusPulse setup in %CD% ===
where git >nul 2>nul || (echo Git is not installed. Get it from https://git-scm.com/download/win & pause & exit /b 1)
if not exist ".git" (
  git init -b main
  git add -A
  git commit -m "CampusPulse: initial import"
) else (
  echo Git repository found:
  git log --oneline -5
)
echo.
where cmake >nul 2>nul && (
  echo === Building from source and running the tests ===
  call build.bat
) || (
  echo CMake not found: skipping the source build. The ready-made bin\CampusPulse.exe still works.
)
echo.
where code >nul 2>nul && (echo Opening VS Code... & code .) || echo VS Code command "code" not found: open this folder in VS Code with File ^> Open Folder.
echo.
echo Done. Start the app any time with run.bat, then open http://127.0.0.1:5000
pause

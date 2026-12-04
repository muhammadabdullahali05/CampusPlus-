@echo off
REM One-time setup on your PC: Git repository, Python packages, tests, then opens VS Code.
cd /d "%~dp0"
echo.
echo === CCMS setup in %CD% ===
where git >nul 2>nul || (echo Git is not installed. Get it from https://git-scm.com/download/win & pause & exit /b 1)
where python >nul 2>nul || (echo Python is not installed. Get it from https://www.python.org/downloads/ & pause & exit /b 1)
if not exist ".git" (
  git init -b main
  git add -A
  git commit -m "CCMS: initial import"
) else (
  echo Git repository found:
  git log --oneline -5
)
echo.
echo === Installing Python packages ===
python -m pip install -r requirements.txt --quiet
echo.
echo === Running the test suite ===
python -m pytest -q
echo.
where code >nul 2>nul && (echo Opening VS Code... & code .) || echo VS Code command "code" not found: open this folder in VS Code with File ^> Open Folder.
echo.
echo Done. Start the app any time with run.bat (or F5 in VS Code), then open http://127.0.0.1:5000
pause

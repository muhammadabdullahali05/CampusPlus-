@echo off
REM Build CampusPulse from the C++ source and run the GoogleTest suite.
REM Needs CMake plus a C++17 compiler: Visual Studio 2019/2022 (Desktop C++) or MinGW-w64 (e.g. from MSYS2).
cd /d "%~dp0"
where cmake >nul 2>nul || (echo CMake is not installed. Get it from https://cmake.org/download/ & pause & exit /b 1)
where g++ >nul 2>nul && (
  cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release || goto :fail
) || (
  cmake -S . -B build || goto :fail
)
cmake --build build --config Release -j 4 || goto :fail
ctest --test-dir build -C Release --output-on-failure || goto :fail
echo.
echo Build and tests OK. Start the app with run.bat
pause
exit /b 0
:fail
echo Build failed. See the messages above.
pause
exit /b 1

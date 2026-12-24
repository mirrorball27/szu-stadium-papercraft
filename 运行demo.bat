@echo off
setlocal
cd /d "%~dp0"

if exist "out\paper_run\demo.exe" (
    start "" /D "out\paper_run" "demo.exe"
    exit /b 0
)

echo demo.exe not found. Run: cmake --build out/build/paper
pause

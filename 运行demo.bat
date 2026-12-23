@echo off
setlocal
cd /d "%~dp0"

if exist "preview\demo.exe" (
    start "" "preview\demo.exe"
    exit /b 0
)

echo demo.exe not found.
pause

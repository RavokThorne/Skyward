@echo off
setlocal
set "game=%~dp0Builds\Skyward-1.0\Windows\Skyward.exe"
if not exist "%game%" (
    echo No build found. Run: python Tools\package.py Skyward-1.0
    pause
    exit /b 1
)
start "" /d "%~dp0Builds\Skyward-1.0\Windows" "%game%"

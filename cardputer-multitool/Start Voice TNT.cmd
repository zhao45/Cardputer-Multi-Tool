@echo off
setlocal
chcp 65001 >nul
title Cardputer Voice TNT Bridge

cd /d "%~dp0windows_bridge"

if not exist ".venv\Scripts\python.exe" (
    echo Voice TNT virtual environment was not found.
    echo.
    echo Expected:
    echo   %CD%\.venv\Scripts\python.exe
    echo.
    echo Create the environment and install the bridge first.
    pause
    exit /b 1
)

if /i "%~1"=="--check" (
    ".venv\Scripts\python.exe" -m cardputer_bridge --help >nul
    if errorlevel 1 exit /b 1
    echo Voice TNT launcher check passed.
    exit /b 0
)

set "VOICE_TNT_AUTO=0"
if /i "%~1"=="--auto" set "VOICE_TNT_AUTO=1"

echo Starting Cardputer Voice TNT Bridge...
echo Keep this window open while using Voice TNT.
echo Press Ctrl+C to stop.
echo.

".venv\Scripts\python.exe" -m cardputer_bridge --debug
set "VOICE_TNT_EXIT_CODE=%ERRORLEVEL%"

echo.
if not "%VOICE_TNT_EXIT_CODE%"=="0" (
    echo Voice TNT stopped with error code %VOICE_TNT_EXIT_CODE%.
) else (
    echo Voice TNT stopped.
)
if "%VOICE_TNT_AUTO%"=="1" if "%VOICE_TNT_EXIT_CODE%"=="0" exit /b 0
pause
exit /b %VOICE_TNT_EXIT_CODE%

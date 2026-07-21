@echo off
setlocal
chcp 65001 >nul

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0windows_bridge\register_protocol.ps1"
set "VOICE_TNT_EXIT_CODE=%ERRORLEVEL%"

echo.
if not "%VOICE_TNT_EXIT_CODE%"=="0" (
    echo Voice TNT protocol registration failed.
) else (
    echo Voice TNT protocol registration completed.
)
pause
exit /b %VOICE_TNT_EXIT_CODE%

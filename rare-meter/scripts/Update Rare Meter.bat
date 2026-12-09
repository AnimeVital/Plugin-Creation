@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0update-rare-meter.ps1" %*
echo.
pause

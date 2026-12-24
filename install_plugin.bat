@echo off
setlocal
chcp 65001 >nul
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install_plugin.ps1"
set "RC=%ERRORLEVEL%"
pause
exit /b %RC%

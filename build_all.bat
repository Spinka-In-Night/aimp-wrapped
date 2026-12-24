@echo off
setlocal
chcp 65001 >nul

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

call "%ROOT%\build_x64.bat"
if errorlevel 1 exit /b 1

call "%ROOT%\build_x86.bat"
if errorlevel 1 exit /b 1

powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\pack_aimppack.ps1"
if errorlevel 1 exit /b 1

echo [OK] Both x64 and x86 DLLs built and packaged into aimp_music_recap.aimppack

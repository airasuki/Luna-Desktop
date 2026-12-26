@echo off
setlocal
cd /d "%~dp0"
if not exist ".installed-350" (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install.ps1"
  if errorlevel 1 (
    echo Please run Luna.cmd again to resume.
    pause
    exit /b 1
  )
)
call Start-Luna.cmd

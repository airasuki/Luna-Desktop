@echo off
setlocal
cd /d "%~dp0"
if not exist ".installed-380" goto install
findstr.exe /I /L /C:"home = %CD%\python" "app\pyvenv.cfg" >nul 2>&1
if not errorlevel 1 goto launch
:install
(
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install.ps1"
  if errorlevel 1 (
    echo Please run Luna.cmd again to resume.
    pause
    exit /b 1
  )
)
:launch
call Start-Luna.cmd

@echo off
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0stop-services.ps1"
if errorlevel 1 pause

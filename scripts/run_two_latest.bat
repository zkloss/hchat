@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0run_two_latest.ps1"
if errorlevel 1 pause

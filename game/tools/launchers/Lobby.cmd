@echo off
setlocal DisableDelayedExpansion
"%~dp0battle.exe"
if errorlevel 1 (
    pause
    exit /b 1
)

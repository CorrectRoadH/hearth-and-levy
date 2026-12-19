@echo off
setlocal DisableDelayedExpansion
"%~dp0HearthAndLevy.exe"
if errorlevel 1 (
    pause
    exit /b 1
)

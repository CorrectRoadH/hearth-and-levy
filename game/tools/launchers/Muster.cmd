@echo off
setlocal DisableDelayedExpansion
"%~dp0HearthAndLevy.exe" --screen town --map muster --seed 913 --paused
if errorlevel 1 (
    pause
    exit /b 1
)

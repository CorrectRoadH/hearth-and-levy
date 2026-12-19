@echo off
setlocal DisableDelayedExpansion
"%~dp0battle.exe" --screen town --map muster --seed 913 --paused
if errorlevel 1 (
    pause
    exit /b 1
)

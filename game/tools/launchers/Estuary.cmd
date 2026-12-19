@echo off
setlocal DisableDelayedExpansion
"%~dp0HearthAndLevy.exe" --screen town --map estuary --rivals 3 --seed 913
if errorlevel 1 (
    pause
    exit /b 1
)

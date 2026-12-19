@echo off
setlocal DisableDelayedExpansion
"%~dp0battle.exe" --screen town --map frontier --rivals 3 --seed 913 --leader entrust --tax 15 --panel leader
if errorlevel 1 (
    pause
    exit /b 1
)

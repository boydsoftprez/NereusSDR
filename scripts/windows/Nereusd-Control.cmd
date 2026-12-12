@echo off
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0Nereusd-Control.ps1" %*
if errorlevel 1 (
    echo.
    echo Nereusd Control could not start or exited with an error.
    pause
    exit /b 1
)

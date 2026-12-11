@echo off
setlocal
cd /d "%~dp0"
set "PSModulePath=%SystemRoot%\System32\WindowsPowerShell\v1.0\Modules"
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0Export-MsrAchievementRules.ps1" -OutputFile "%~dp0private\MSR-343-rules.json" %*
set "MSR_EXPORT_EXIT=%ERRORLEVEL%"
if /i "%~1"=="-CheckOnly" exit /b %MSR_EXPORT_EXIT%
echo.
pause
exit /b %MSR_EXPORT_EXIT%

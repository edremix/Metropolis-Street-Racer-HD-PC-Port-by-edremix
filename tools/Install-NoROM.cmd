@echo off
setlocal
set "PSModulePath=%SystemRoot%\System32\WindowsPowerShell\v1.0\Modules"
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0Install.ps1" %*
set "MSR_INSTALL_EXIT=%errorlevel%"
if not "%MSR_INSTALL_EXIT%"=="0" pause
exit /b %MSR_INSTALL_EXIT%

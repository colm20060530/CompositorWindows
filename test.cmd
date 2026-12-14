@echo off
cd /d "%~dp0"
pwsh.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0verify.ps1"
set "TEST_EXIT=%ERRORLEVEL%"
echo.
if "%TEST_EXIT%"=="0" (echo Automated checks passed. See test-results\latest.txt and TESTING.zh-CN.md.) else (echo Tests failed. See test-results\latest.txt.)
pause
exit /b %TEST_EXIT%

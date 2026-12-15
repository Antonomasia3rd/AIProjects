@echo off
setlocal
cd /d "%~dp0"
where node >nul 2>&1
if errorlevel 1 (
  echo ERROR: Node.js ^(node^) was not found in PATH.
  pause
  exit /b 1
)
echo.
echo Minecraft-Bedrock-AFK v1.7.17 diagnostic overlay
echo ------------------------------------------------
echo bot.js is NOT modified by this launcher.
echo Diagnostic JSONL will be written under .\diag\
echo.
node -r ".\respawn-lifecycle-diag-preload.js" ".\bot.js"
set "RC=%ERRORLEVEL%"
echo.
echo Node exited with code %RC%.
if not "%RC%"=="0" pause
exit /b %RC%

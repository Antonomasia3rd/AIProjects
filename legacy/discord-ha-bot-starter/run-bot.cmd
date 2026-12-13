@echo off
setlocal
cd /d "%~dp0"

if not exist "logs" mkdir "logs"

if not exist "dist\watchdog.js" (
  echo [%date% %time%] ERROR: dist\watchdog.js not found. Run "npm run build" first.>>"logs\launcher.log"
  echo ERROR: dist\watchdog.js not found. Run "npm run build" first.
  exit /b 1
)

echo [%date% %time%] Starting bot...>>"logs\launcher.log"
node dist\watchdog.js >>"logs\bot.log" 2>&1
set "BOT_EXIT_CODE=%ERRORLEVEL%"

echo [%date% %time%] Bot exited with code %BOT_EXIT_CODE%.>>"logs\launcher.log"
exit /b %BOT_EXIT_CODE%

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
echo Minecraft-Bedrock-AFK v1.7.23 - VANILLA REFERENCE RELAY
echo ========================================================
echo Official Minecraft -^> localhost relay -^> Nifirealm
echo PASSIVE CAPTURE ONLY. No packet modifications.
echo.
echo Default local address for Minecraft:
echo   127.0.0.1 : 19132
echo.
echo Upstream target:
echo   Set MC_REF_TARGET_HOST and MC_REF_TARGET_PORT (or MC_HOST and MC_PORT)
echo   before running so the relay does not loop back to 127.0.0.1:19132.
echo.
echo First run may request Microsoft/Xbox device-code sign-in in this terminal.
echo.

node ".\vanilla-respawn-reference-relay.js"
set "RC=%ERRORLEVEL%"

echo.
echo Node exited with code %RC%.
if not "%RC%"=="0" pause
exit /b %RC%

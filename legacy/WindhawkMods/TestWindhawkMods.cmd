@echo off
setlocal EnableExtensions

set "ROOT=%~dp0"
set "COMPILE_SCRIPT=%ROOT%..\..\tools\TestWindhawkModsCompile.ps1"

if not exist "%COMPILE_SCRIPT%" (
    echo ERROR: Expected compile script not found: %COMPILE_SCRIPT%
    exit /b 1
)

call :RequireUIAccessSource "std::atomic_load_explicit"
if errorlevel 1 exit /b 1
call :RequireUIAccessSource "std::atomic_store_explicit"
if errorlevel 1 exit /b 1
call :RequireUIAccessSource "SettingsSnapshot settings = GetSettingsSnapshot"
if errorlevel 1 exit /b 1
call :ForbidUIAccessSource "g_uiAccessTargetPatterns"
if errorlevel 1 exit /b 1
call :RequireAppsFolderSource "PidlsCompareEqual"
if errorlevel 1 exit /b 1
call :RequireAppsFolderSource "m_extraSuppressed"
if errorlevel 1 exit /b 1
call :RequireAppsFolderSource "folder->CompareIDs"
if errorlevel 1 exit /b 1

where pwsh >nul 2>nul
if %errorlevel%==0 (
    pwsh -NoProfile -ExecutionPolicy Bypass -File "%COMPILE_SCRIPT%" %*
) else (
    powershell -NoProfile -ExecutionPolicy Bypass -File "%COMPILE_SCRIPT%" %*
)
exit /b %errorlevel%

:RequireUIAccessSource
%SystemRoot%\System32\findstr.exe /L /C:%1 "%ROOT%local@always-uiaccess.wh.cpp" >nul
if errorlevel 1 (
    echo ERROR: Always UIAccess settings snapshot guard is missing required source: %~1
    exit /b 1
)
exit /b 0

:ForbidUIAccessSource
%SystemRoot%\System32\findstr.exe /L /C:%1 "%ROOT%local@always-uiaccess.wh.cpp" >nul
if not errorlevel 1 (
    echo ERROR: Always UIAccess reintroduced unsafe mutable settings source: %~1
    exit /b 1
)
exit /b 0

:RequireAppsFolderSource
%SystemRoot%\System32\findstr.exe /L /C:%1 "%ROOT%local@appsfolder-unhide-hidden-apps.wh.cpp" >nul
if errorlevel 1 (
    echo ERROR: AppsFolder duplicate-suppression guard is missing required source: %~1
    exit /b 1
)
exit /b 0

@echo off
setlocal EnableExtensions

set "ROOT=%~dp0"
set "COMPILER=%WINDHAWK_COMPILER%"

if not defined COMPILER if exist "%ProgramFiles%\Windhawk\Compiler\bin\clang++.exe" set "COMPILER=%ProgramFiles%\Windhawk\Compiler\bin\clang++.exe"
if not defined COMPILER if exist "D:\Program Files\Windhawk\Compiler\bin\clang++.exe" set "COMPILER=D:\Program Files\Windhawk\Compiler\bin\clang++.exe"
if not defined COMPILER (
    echo ERROR: Windhawk clang++.exe was not found. Set WINDHAWK_COMPILER to its full path.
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

for %%A in (x86_64 i686) do (
    for %%F in (
        "local@always-uiaccess.wh.cpp"
        "local@appsfolder-unhide-hidden-apps.wh.cpp"
    ) do (
        echo Checking %%~F for %%A...
        "%COMPILER%" -x c++ -std=c++23 -target %%A-w64-mingw32 -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -D_WIN32_IE=0x0A00 -DNTDDI_VERSION=0x0A000008 -D__USE_MINGW_ANSI_STDIO=0 -DWH_MOD -DWH_EDITING -include windhawk_api.h -Wall -Wextra -Werror -Wno-unused-parameter -Wno-missing-field-initializers -Wno-cast-function-type-mismatch -fsyntax-only "%ROOT%%%~F"
        if errorlevel 1 exit /b 1
    )
)

echo Checking local@snipping-tool-border-fix.wh.cpp for x86_64...
"%COMPILER%" -x c++ -std=c++23 -target x86_64-w64-mingw32 -DUNICODE -D_UNICODE -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -D_WIN32_IE=0x0A00 -DNTDDI_VERSION=0x0A000008 -D__USE_MINGW_ANSI_STDIO=0 -DWH_MOD -DWH_EDITING -include windhawk_api.h -Wall -Wextra -Werror -Wno-unused-parameter -Wno-missing-field-initializers -Wno-cast-function-type-mismatch -fsyntax-only "%ROOT%local@snipping-tool-border-fix.wh.cpp"
if errorlevel 1 exit /b 1

echo Windhawk mod source checks passed for x64 and x86.
exit /b 0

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

@echo off
setlocal EnableExtensions EnableDelayedExpansion

set "ROOT=%~dp0"
set "VCVARS="

if not defined DESKTOPSTUB_PRODUCT_NAME set "DESKTOPSTUB_PRODUCT_NAME=DesktopStub"
if not defined DESKTOPSTUB_HOST_EXE_NAME set "DESKTOPSTUB_HOST_EXE_NAME=%DESKTOPSTUB_PRODUCT_NAME%.exe"
if not defined DESKTOPSTUB_BROKER_EXE_NAME set "DESKTOPSTUB_BROKER_EXE_NAME=%DESKTOPSTUB_PRODUCT_NAME%LiveTileBroker.exe"
if not defined DESKTOPSTUB_LAUNCHER_EXE_NAME set "DESKTOPSTUB_LAUNCHER_EXE_NAME=%DESKTOPSTUB_PRODUCT_NAME%TileLauncher.exe"
if not defined DESKTOPSTUB_ENABLE_HARDWARE_SOURCES set "DESKTOPSTUB_ENABLE_HARDWARE_SOURCES=1"
if not defined DESKTOPSTUB_OPTIMIZE set "DESKTOPSTUB_OPTIMIZE=1"
if not defined DESKTOPSTUB_RELEASE_TAG_PREFIX set "DESKTOPSTUB_RELEASE_TAG_PRODUCT=!DESKTOPSTUB_PRODUCT_NAME: =!"
if not defined DESKTOPSTUB_RELEASE_TAG_PREFIX if not defined DESKTOPSTUB_RELEASE_TAG_PRODUCT set "DESKTOPSTUB_RELEASE_TAG_PRODUCT=DesktopStub"
if not defined DESKTOPSTUB_RELEASE_TAG_PREFIX set "DESKTOPSTUB_RELEASE_TAG_PREFIX=!DESKTOPSTUB_RELEASE_TAG_PRODUCT!-v"
call :ValidateBuildValue "DESKTOPSTUB_PRODUCT_NAME"
if errorlevel 1 exit /b 1
call :ValidateBuildValue "DESKTOPSTUB_HOST_EXE_NAME"
if errorlevel 1 exit /b 1
call :ValidateBuildValue "DESKTOPSTUB_BROKER_EXE_NAME"
if errorlevel 1 exit /b 1
call :ValidateBuildValue "DESKTOPSTUB_LAUNCHER_EXE_NAME"
if errorlevel 1 exit /b 1
call :ValidateBuildValue "DESKTOPSTUB_ENABLE_HARDWARE_SOURCES"
if errorlevel 1 exit /b 1
call :ValidateBuildBoolean "DESKTOPSTUB_ENABLE_HARDWARE_SOURCES" "%DESKTOPSTUB_ENABLE_HARDWARE_SOURCES%"
if errorlevel 1 exit /b 1
call :ValidateBuildValue "DESKTOPSTUB_OPTIMIZE"
if errorlevel 1 exit /b 1
call :ValidateBuildBoolean "DESKTOPSTUB_OPTIMIZE" "%DESKTOPSTUB_OPTIMIZE%"
if errorlevel 1 exit /b 1
set "OPTIMIZATION_FLAGS=/Od /fp:precise /bigobj"
if "%DESKTOPSTUB_OPTIMIZE%"=="1" set "OPTIMIZATION_FLAGS=/O2 /fp:precise /bigobj"
call :ValidateBuildValue "DESKTOPSTUB_RELEASE_TAG_PREFIX"
if errorlevel 1 exit /b 1
if defined DESKTOPSTUB_RELEASE_TAG call :ValidateBuildValue "DESKTOPSTUB_RELEASE_TAG"
if errorlevel 1 exit /b 1
if defined DESKTOPSTUB_VERSION call :ValidateBuildValue "DESKTOPSTUB_VERSION"
if errorlevel 1 exit /b 1
call :StringLength "%DESKTOPSTUB_RELEASE_TAG_PREFIX%" DESKTOPSTUB_RELEASE_TAG_PREFIX_LEN
for %%F in ("%DESKTOPSTUB_HOST_EXE_NAME%") do set "DESKTOPSTUB_HOST_BASE=%%~nF"
for %%F in ("%DESKTOPSTUB_BROKER_EXE_NAME%") do set "DESKTOPSTUB_BROKER_BASE=%%~nF"
set "OBJECT_DIR=build\obj\%DESKTOPSTUB_HOST_BASE%"

if defined VCINSTALLDIR if exist "%VCINSTALLDIR%\Auxiliary\Build\vcvars64.bat" set "VCVARS=%VCINSTALLDIR%\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if defined VSINSTALLDIR if exist "%VSINSTALLDIR%\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%VSINSTALLDIR%\VC\Auxiliary\Build\vcvars64.bat"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not defined VCVARS if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        if not defined VCVARS if exist "%%I\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
    )
)

for %%D in ("%ProgramFiles%" "%ProgramFiles(x86)%" "D:\Program Files" "D:\Program Files (x86)") do (
    for %%Y in (2022 2019) do (
        for %%E in (BuildTools Community Professional Enterprise) do (
            if not defined VCVARS if exist "%%~D\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%~D\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat"
        )
    )
)

if defined VCVARS goto HaveVcvars
echo ERROR: vcvars64.bat not found. Install Visual Studio Build Tools with the C++ workload.
exit /b 1

:HaveVcvars
echo Using "%VCVARS%"
call "%VCVARS%" >nul
if errorlevel 1 exit /b %errorlevel%

pushd "%ROOT%" || exit /b 1
if not exist "build" mkdir "build"
if errorlevel 1 (
    popd
    exit /b %errorlevel%
)
if not exist "build\" (
    echo ERROR: build exists but is not a directory.
    popd
    exit /b 1
)
if not exist "build\obj" mkdir "build\obj"
if errorlevel 1 (
    popd
    exit /b %errorlevel%
)
if not exist "%OBJECT_DIR%" mkdir "%OBJECT_DIR%"
if errorlevel 1 (
    popd
    exit /b %errorlevel%
)

if /i "%DESKTOPSTUB_REFRESH_TAGS%"=="1" if not defined DESKTOPSTUB_VERSION if not defined DESKTOPSTUB_RELEASE_TAG call :RefreshDesktopStubTags
call :ResolveDesktopStubVersion
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
call :ValidateBuildValue "DESKTOPSTUB_RELEASE_TAG"
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
set "VERSION_DEFINES=/DDESKTOPSTUB_VERSION_MAJOR=%DESKTOPSTUB_VERSION_MAJOR% /DDESKTOPSTUB_VERSION_MINOR=%DESKTOPSTUB_VERSION_MINOR% /DDESKTOPSTUB_VERSION_BUILD=%DESKTOPSTUB_VERSION_BUILD% /DDESKTOPSTUB_VERSION_REVISION=%DESKTOPSTUB_VERSION_REVISION%"
set "RC_VERSION_DEFINES=/dDESKTOPSTUB_VERSION_MAJOR=%DESKTOPSTUB_VERSION_MAJOR% /dDESKTOPSTUB_VERSION_MINOR=%DESKTOPSTUB_VERSION_MINOR% /dDESKTOPSTUB_VERSION_BUILD=%DESKTOPSTUB_VERSION_BUILD% /dDESKTOPSTUB_VERSION_REVISION=%DESKTOPSTUB_VERSION_REVISION%"
set CPP_INCLUDE_DEFINES=/I"%OBJECT_DIR%"
set "CPP_FEATURE_DEFINES=/DDESKTOPSTUB_ENABLE_HARDWARE_SOURCES=%DESKTOPSTUB_ENABLE_HARDWARE_SOURCES%"
set "CPP_VERSION_DEFINES_FILE=%OBJECT_DIR%\DesktopStubVersionDefines.inc"
set "RC_HOST_DEFINES_FILE=%OBJECT_DIR%\DesktopStubHostResourceDefines.rc.inc"
set "RC_BROKER_DEFINES_FILE=%OBJECT_DIR%\DesktopStubBrokerResourceDefines.rc.inc"
set "RC_LAUNCHER_DEFINES_FILE=%OBJECT_DIR%\DesktopStubLauncherResourceDefines.rc.inc"
call :WriteCppVersionDefines "%CPP_VERSION_DEFINES_FILE%" "%DESKTOPSTUB_RELEASE_TAG%"
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
call :WriteRcDefines "%RC_HOST_DEFINES_FILE%" "%DESKTOPSTUB_PRODUCT_NAME%" "%DESKTOPSTUB_PRODUCT_NAME%" "%DESKTOPSTUB_HOST_EXE_NAME%" "%DESKTOPSTUB_HOST_EXE_NAME%"
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
call :WriteRcDefines "%RC_BROKER_DEFINES_FILE%" "%DESKTOPSTUB_PRODUCT_NAME%" "%DESKTOPSTUB_PRODUCT_NAME%" "%DESKTOPSTUB_BROKER_EXE_NAME%" "%DESKTOPSTUB_BROKER_EXE_NAME%"
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
call :WriteRcDefines "%RC_LAUNCHER_DEFINES_FILE%" "%DESKTOPSTUB_PRODUCT_NAME%" "%DESKTOPSTUB_PRODUCT_NAME%" "%DESKTOPSTUB_LAUNCHER_EXE_NAME%" "%DESKTOPSTUB_LAUNCHER_EXE_NAME%"
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
set RC_INCLUDE_DEFINES=/i"%OBJECT_DIR%"
echo %DESKTOPSTUB_PRODUCT_NAME% version: %DESKTOPSTUB_RELEASE_TAG% (%DESKTOPSTUB_VERSION%)

rem ---------------------------------------------------------------------------
rem Build policy:
rem   Older revisions had argument-controlled targets such as win8, win81,
rem   broker, helpers, background, experiments, all, and check. That made local
rem   builds ambiguous: the Windows 8/8.1 manifest path could be selected at
rem   runtime while the packaged broker helper had not been built.
rem
rem   The script now deliberately ignores every argument and always builds the
rem   same stable target set:
rem     - %DESKTOPSTUB_HOST_EXE_NAME%
rem     - %DESKTOPSTUB_BROKER_EXE_NAME%
rem     - DesktopStubTileLauncher.exe (transient per-tile Registration launcher)
rem
rem   The experimental background-task DLL remains in the source tree for
rem   research, but it is not part of the normal one-command build.
rem ---------------------------------------------------------------------------
if not "%~1"=="" (
    echo [i] BuildDesktopStub.cmd now ignores build arguments and always builds the same target set.
    echo [i] One or more arguments were supplied and ignored.
)

set "OUT_EXE=build\%DESKTOPSTUB_HOST_EXE_NAME%"
set "OBJ_FILE=%OBJECT_DIR%\%DESKTOPSTUB_HOST_BASE%.obj"
set "RES_FILE=%OBJECT_DIR%\DesktopStub.res"
set "BROKER_EXE=build\%DESKTOPSTUB_BROKER_EXE_NAME%"
set "BROKER_OBJ=%OBJECT_DIR%\%DESKTOPSTUB_BROKER_BASE%.obj"
set "BROKER_RES=%OBJECT_DIR%\LiveTileBroker.res"

echo Building packaged Live Tile broker...
rc /nologo %RC_VERSION_DEFINES% %RC_INCLUDE_DEFINES% /fo"%BROKER_RES%" LiveTileBroker.rc
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
cl /nologo %OPTIMIZATION_FLAGS% /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE %VERSION_DEFINES% %CPP_INCLUDE_DEFINES% LiveTileBroker.cpp "%BROKER_RES%" /Fe"%BROKER_EXE%" /Fo"%BROKER_OBJ%" /link kernel32.lib windowsapp.lib runtimeobject.lib ole32.lib /SUBSYSTEM:WINDOWS
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
if exist "%BROKER_EXE%.manifest" (
    echo Embedding packaged Live Tile broker manifest...
    mt /nologo -manifest "%BROKER_EXE%.manifest" -outputresource:"%BROKER_EXE%;#1"
    if errorlevel 1 (
        set "STATUS=!ERRORLEVEL!"
        popd
        exit /b !STATUS!
    )
)

echo Building transient tile launcher...
rc /nologo %RC_VERSION_DEFINES% %RC_INCLUDE_DEFINES% /fo"%OBJECT_DIR%\TileLauncher.res" TileLauncher.rc
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
cl /nologo %OPTIMIZATION_FLAGS% /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE TileLauncher.cpp "%OBJECT_DIR%\TileLauncher.res" /Fe"build\%DESKTOPSTUB_LAUNCHER_EXE_NAME%" /Fo"%OBJECT_DIR%\DesktopStubTileLauncher.obj" /link user32.lib shell32.lib ole32.lib uuid.lib /SUBSYSTEM:WINDOWS
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
if exist "build\%DESKTOPSTUB_LAUNCHER_EXE_NAME%.manifest" (
    mt /nologo -manifest "build\%DESKTOPSTUB_LAUNCHER_EXE_NAME%.manifest" -outputresource:"build\%DESKTOPSTUB_LAUNCHER_EXE_NAME%;#1"
    if errorlevel 1 (
        set "STATUS=!ERRORLEVEL!"
        popd
        exit /b !STATUS!
    )
)
echo Building main DesktopStub host...
rc /nologo %RC_VERSION_DEFINES% %RC_INCLUDE_DEFINES% /fo"%RES_FILE%" DesktopStub.rc
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
if not exist "%OBJECT_DIR%\discord" (
    mkdir "%OBJECT_DIR%\discord"
    if errorlevel 1 (
        popd
        exit /b 1
    )
)
cl /nologo /MP %OPTIMIZATION_FLAGS% /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE /c ..\dependencies\DiscordRPC\service.cpp ..\dependencies\DiscordRPC\profile_edit.cpp /Fo"%OBJECT_DIR%\discord\\"
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
if not exist "%OBJECT_DIR%\core" (
    mkdir "%OBJECT_DIR%\core"
    if errorlevel 1 (
        popd
        exit /b 1
    )
)
cl /nologo /MP %OPTIMIZATION_FLAGS% /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE %VERSION_DEFINES% %CPP_INCLUDE_DEFINES% /c ..\dependencies\DesktopStub\core\ga_version.cpp ..\dependencies\DesktopStub\core\tile_text_layout_core.cpp /Fo"%OBJECT_DIR%\core\\"
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
lib /nologo /OUT:"%OBJECT_DIR%\DesktopStubCore.lib" "%OBJECT_DIR%\core\ga_version.obj" "%OBJECT_DIR%\core\tile_text_layout_core.obj"
if errorlevel 1 (
    set "STATUS=!ERRORLEVEL!"
    popd
    exit /b !STATUS!
)
set "HARDWARE_OBJECTS="
set "HARDWARE_LINK_LIBRARIES="
if "%DESKTOPSTUB_ENABLE_HARDWARE_SOURCES%"=="1" (
    echo Building optional hardware source support...
    if not exist "%OBJECT_DIR%\asus" (
        mkdir "%OBJECT_DIR%\asus"
        if errorlevel 1 (
            popd
            exit /b 1
        )
    )
    cl /nologo /MP %OPTIMIZATION_FLAGS% /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE /c ..\dependencies\asusblink\service.cpp ..\dependencies\asusblink\native_backend.cpp /Fo"%OBJECT_DIR%\asus\\"
    if errorlevel 1 (
        set "STATUS=!ERRORLEVEL!"
        popd
        exit /b !STATUS!
    )
    set HARDWARE_OBJECTS="%OBJECT_DIR%\asus\service.obj" "%OBJECT_DIR%\asus\native_backend.obj"
    set "HARDWARE_LINK_LIBRARIES=pdh.lib"
) else (
    echo [i] Optional hardware sources are excluded from this host build.
)
cl /nologo %OPTIMIZATION_FLAGS% /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE %VERSION_DEFINES% %CPP_FEATURE_DEFINES% %CPP_INCLUDE_DEFINES% DesktopStub.cpp "%RES_FILE%" "%OBJECT_DIR%\DesktopStubCore.lib" "%OBJECT_DIR%\discord\service.obj" "%OBJECT_DIR%\discord\profile_edit.obj" %HARDWARE_OBJECTS% /Fe"%OUT_EXE%" /Fo"%OBJ_FILE%" /link kernel32.lib gdiplus.lib windowscodecs.lib gdi32.lib user32.lib shlwapi.lib shell32.lib ole32.lib uuid.lib comdlg32.lib advapi32.lib winhttp.lib crypt32.lib %HARDWARE_LINK_LIBRARIES% windowsapp.lib runtimeobject.lib version.lib "..\dependencies\third_party\WebView2\x64\WebView2LoaderStatic.lib" /SUBSYSTEM:WINDOWS
set "STATUS=!ERRORLEVEL!"
if not "!STATUS!"=="0" (
    popd
    exit /b !STATUS!
)
if exist "%OUT_EXE%.manifest" (
    echo Embedding main DesktopStub host manifest...
    mt /nologo -manifest "%OUT_EXE%.manifest" -outputresource:"%OUT_EXE%;#1"
    if errorlevel 1 (
        set "STATUS=!ERRORLEVEL!"
        popd
        exit /b !STATUS!
    )
)
popd

exit /b !STATUS!

:ValidateBuildValue
setlocal DisableDelayedExpansion
set "BUILD_VALUE_NAME=%~1"
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "$n=$env:BUILD_VALUE_NAME; $v=[Environment]::GetEnvironmentVariable($n, 'Process'); if ([string]::IsNullOrEmpty($v)) { Write-Host ('ERROR: {0} cannot be empty.' -f $n); [Environment]::Exit(1) }; $bad=$false; foreach ($c in @(0,10,13,33,34,37,38,40,41,60,62,94,124)) { if ($v.Contains([char]$c)) { $bad=$true } }; if ($bad) { Write-Host ('ERROR: {0} contains command-shell metacharacters, control characters, or quotes that are not supported: {1}' -f $n, $v); [Environment]::Exit(1) }; if ($n -eq 'DESKTOPSTUB_HOST_EXE_NAME' -or $n -eq 'DESKTOPSTUB_BROKER_EXE_NAME' -or $n -eq 'DESKTOPSTUB_LAUNCHER_EXE_NAME') { foreach ($c in @(42,47,58,63,92)) { if ($v.Contains([char]$c)) { Write-Host ('ERROR: {0} must be a valid file name, not a path or wildcard: {1}' -f $n, $v); [Environment]::Exit(1) } }; if ($v.EndsWith(' ') -or $v.EndsWith('.') -or $v -eq '.' -or $v -eq '..') { Write-Host ('ERROR: {0} must not end in a space/dot or use a relative-directory name: {1}' -f $n, $v); [Environment]::Exit(1) } }; if ($n -eq 'DESKTOPSTUB_PRODUCT_NAME' -or $n -eq 'DESKTOPSTUB_RELEASE_TAG') { if ($v.Contains([char]92)) { Write-Host ('ERROR: {0} must not contain backslashes: {1}' -f $n, $v); [Environment]::Exit(1) } }; if ($n -eq 'DESKTOPSTUB_RELEASE_TAG_PREFIX') { foreach ($c in @(9,10,13,32,42,63,91,92,126)) { if ($v.Contains([char]$c)) { Write-Host ('ERROR: {0} contains whitespace or characters that are invalid in a Git tag prefix: {1}' -f $n, $v); [Environment]::Exit(1) } }; if ($v.Contains('..') -or $v.Contains('@{') -or $v.EndsWith('.') -or $v.EndsWith('/')) { Write-Host ('ERROR: {0} is not a valid Git tag prefix: {1}' -f $n, $v); [Environment]::Exit(1) } }; [Environment]::Exit(0)"
set "STATUS=%ERRORLEVEL%"
endlocal & exit /b %STATUS%

:ValidateBuildBoolean
if "%~2"=="0" exit /b 0
if "%~2"=="1" exit /b 0
echo ERROR: %~1 must be 0 or 1.
exit /b 1

:WriteRcDefines
> "%~1" echo #define DESKTOPSTUB_PRODUCT_NAME "%~2"
if errorlevel 1 exit /b %ERRORLEVEL%
>> "%~1" echo #define DESKTOPSTUB_COMPANY_NAME "%~3"
if errorlevel 1 exit /b %ERRORLEVEL%
>> "%~1" echo #define DESKTOPSTUB_INTERNAL_NAME "%~4"
if errorlevel 1 exit /b %ERRORLEVEL%
>> "%~1" echo #define DESKTOPSTUB_ORIGINAL_FILENAME "%~5"
if errorlevel 1 exit /b %ERRORLEVEL%
exit /b 0

:WriteCppVersionDefines
> "%~1" echo #define DESKTOPSTUB_RELEASE_TAG "%~2"
if errorlevel 1 exit /b %ERRORLEVEL%
exit /b 0

:RefreshDesktopStubTags
where git.exe >nul 2>nul
if errorlevel 1 exit /b 0
git rev-parse --is-inside-work-tree >nul 2>nul
if errorlevel 1 exit /b 0
git remote get-url origin >nul 2>nul
if errorlevel 1 exit /b 0
git fetch --quiet --tags origin
if errorlevel 1 echo [!] Could not refresh DesktopStub release tags from origin; continuing with local tags.
exit /b 0

:ResolveDesktopStubVersion
set "DESKTOPSTUB_VERSION_MAJOR="
set "DESKTOPSTUB_VERSION_MINOR="
set "DESKTOPSTUB_VERSION_BUILD="
set "DESKTOPSTUB_VERSION_REVISION="
if defined DESKTOPSTUB_VERSION (
    call :ParseDesktopStubVersion "%DESKTOPSTUB_VERSION%"
    if errorlevel 1 exit /b !ERRORLEVEL!
    rem Only the major part ever changes; a new build takes the next major.
    if not "!DESKTOPSTUB_VERSION_MINOR!.!DESKTOPSTUB_VERSION_BUILD!.!DESKTOPSTUB_VERSION_REVISION!"=="0.0.0" (
        echo ERROR: DesktopStub versions change only in the major part. Use N.0.0.0 with the next major instead of "!DESKTOPSTUB_VERSION!".
        exit /b 1
    )
    if !DESKTOPSTUB_VERSION_MAJOR! LSS 1 (
        echo ERROR: DesktopStub major version must be at least 1 instead of "!DESKTOPSTUB_VERSION!".
        exit /b 1
    )
    if not defined DESKTOPSTUB_RELEASE_TAG (
        set "DESKTOPSTUB_RELEASE_TAG=!DESKTOPSTUB_RELEASE_TAG_PREFIX!!DESKTOPSTUB_VERSION_MAJOR!"
    ) else (
        call :DesktopStubReleaseTagMajor "!DESKTOPSTUB_RELEASE_TAG!"
        if not "!DESKTOPSTUB_TAG_NUMBER_VALID!"=="1" (
            echo ERROR: DESKTOPSTUB_RELEASE_TAG must look like %DESKTOPSTUB_RELEASE_TAG_PREFIX%N or %DESKTOPSTUB_RELEASE_TAG_PREFIX%N-suffix: "!DESKTOPSTUB_RELEASE_TAG!"
            exit /b 1
        )
        if not "!DESKTOPSTUB_TAG_NUMBER!"=="!DESKTOPSTUB_VERSION_MAJOR!" (
            echo ERROR: DESKTOPSTUB_RELEASE_TAG major version ^(!DESKTOPSTUB_TAG_NUMBER!^) does not match DESKTOPSTUB_VERSION ^(!DESKTOPSTUB_VERSION!^).
            exit /b 1
        )
    )
    exit /b 0
)

if defined DESKTOPSTUB_RELEASE_TAG (
    call :VersionFromDesktopStubReleaseTag "%DESKTOPSTUB_RELEASE_TAG%"
    if errorlevel 1 exit /b !ERRORLEVEL!
    exit /b 0
)

set "LATEST_DESKTOPSTUB_TAG="
set "LATEST_DESKTOPSTUB_TAG_NUMBER=0"
for /f "delims=" %%T in ('git tag --points-at HEAD --list "%DESKTOPSTUB_RELEASE_TAG_PREFIX%*" --sort=-v:refname 2^>nul') do (
    call :DesktopStubReleaseTagNumber "%%T"
    if "!DESKTOPSTUB_TAG_NUMBER_VALID!"=="1" if not defined LATEST_DESKTOPSTUB_TAG (
        set "LATEST_DESKTOPSTUB_TAG=%%T"
        set "LATEST_DESKTOPSTUB_TAG_NUMBER=!DESKTOPSTUB_TAG_NUMBER!"
    )
)

if defined LATEST_DESKTOPSTUB_TAG (
    set "DESKTOPSTUB_RELEASE_TAG=!LATEST_DESKTOPSTUB_TAG!"
    set "DESKTOPSTUB_VERSION_MAJOR=!LATEST_DESKTOPSTUB_TAG_NUMBER!"
    set "DESKTOPSTUB_VERSION_MINOR=0"
    set "DESKTOPSTUB_VERSION_BUILD=0"
    set "DESKTOPSTUB_VERSION_REVISION=0"
    set "DESKTOPSTUB_VERSION=!DESKTOPSTUB_VERSION_MAJOR!.0.0.0"
    exit /b 0
)

set "MAX_DESKTOPSTUB_TAG_NUMBER=0"
for /f "delims=" %%T in ('git tag --list "%DESKTOPSTUB_RELEASE_TAG_PREFIX%*" --sort=-v:refname 2^>nul') do (
    call :DesktopStubReleaseTagNumber "%%T"
    if "!DESKTOPSTUB_TAG_NUMBER_VALID!"=="1" if !DESKTOPSTUB_TAG_NUMBER! GTR !MAX_DESKTOPSTUB_TAG_NUMBER! (
        set "MAX_DESKTOPSTUB_TAG_NUMBER=!DESKTOPSTUB_TAG_NUMBER!"
    )
)

if %MAX_DESKTOPSTUB_TAG_NUMBER% LEQ 0 if not "%DESKTOPSTUB_ALLOW_INITIAL_VERSION%"=="1" (
    echo ERROR: No %DESKTOPSTUB_RELEASE_TAG_PREFIX%* git tags were found. Fetch tags, set DESKTOPSTUB_RELEASE_TAG/DESKTOPSTUB_VERSION explicitly, or set DESKTOPSTUB_ALLOW_INITIAL_VERSION=1 to allow 1.0.0.0.
    exit /b 1
)

set /a NEXT_DESKTOPSTUB_TAG_NUMBER=MAX_DESKTOPSTUB_TAG_NUMBER+1
if %NEXT_DESKTOPSTUB_TAG_NUMBER% LSS 1 set "NEXT_DESKTOPSTUB_TAG_NUMBER=1"
if %NEXT_DESKTOPSTUB_TAG_NUMBER% GTR 65535 (
    echo ERROR: DesktopStub release version exceeds the AppX/Win32 version limit: %NEXT_DESKTOPSTUB_TAG_NUMBER%
    exit /b 1
)
set "DESKTOPSTUB_RELEASE_TAG=%DESKTOPSTUB_RELEASE_TAG_PREFIX%%NEXT_DESKTOPSTUB_TAG_NUMBER%"
set "DESKTOPSTUB_VERSION_MAJOR=%NEXT_DESKTOPSTUB_TAG_NUMBER%"
set "DESKTOPSTUB_VERSION_MINOR=0"
set "DESKTOPSTUB_VERSION_BUILD=0"
set "DESKTOPSTUB_VERSION_REVISION=0"
set "DESKTOPSTUB_VERSION=%DESKTOPSTUB_VERSION_MAJOR%.0.0.0"
exit /b 0

:VersionFromDesktopStubReleaseTag
call :DesktopStubReleaseTagNumber "%~1"
if not "%DESKTOPSTUB_TAG_NUMBER_VALID%"=="1" (
    echo ERROR: DESKTOPSTUB_RELEASE_TAG must look like %DESKTOPSTUB_RELEASE_TAG_PREFIX%N: "%~1"
    exit /b 1
)
set "DESKTOPSTUB_VERSION_MAJOR=%DESKTOPSTUB_TAG_NUMBER%"
set "DESKTOPSTUB_VERSION_MINOR=0"
set "DESKTOPSTUB_VERSION_BUILD=0"
set "DESKTOPSTUB_VERSION_REVISION=0"
set "DESKTOPSTUB_VERSION=%DESKTOPSTUB_VERSION_MAJOR%.0.0.0"
exit /b 0

:DesktopStubReleaseTagNumber
set "DESKTOPSTUB_TAG_NUMBER_VALID=0"
set "DESKTOPSTUB_TAG_NUMBER=0"
set "TAG_VALUE=%~1"
if /i not "!TAG_VALUE:~0,%DESKTOPSTUB_RELEASE_TAG_PREFIX_LEN%!"=="%DESKTOPSTUB_RELEASE_TAG_PREFIX%" exit /b 0
set "TAG_NUMBER=!TAG_VALUE:~%DESKTOPSTUB_RELEASE_TAG_PREFIX_LEN%!"
if "!TAG_NUMBER!"=="" exit /b 0
echo(!TAG_NUMBER!| findstr /r "^[0-9][0-9]*$" >nul
if errorlevel 1 exit /b 0
set "PARSED_TAG_NUMBER_TEXT="
for /f "tokens=* delims=0" %%Z in ("!TAG_NUMBER!") do set "PARSED_TAG_NUMBER_TEXT=%%Z"
if not defined PARSED_TAG_NUMBER_TEXT set "PARSED_TAG_NUMBER_TEXT=0"
if not "!PARSED_TAG_NUMBER_TEXT:~5,1!"=="" exit /b 0
set /a PARSED_TAG_NUMBER=!PARSED_TAG_NUMBER_TEXT! 2>nul
if errorlevel 1 exit /b 0
if !PARSED_TAG_NUMBER! LSS 1 exit /b 0
if !PARSED_TAG_NUMBER! GTR 65535 exit /b 0
set "DESKTOPSTUB_TAG_NUMBER_VALID=1"
set "DESKTOPSTUB_TAG_NUMBER=!PARSED_TAG_NUMBER!"
exit /b 0

:DesktopStubReleaseTagMajor
set "DESKTOPSTUB_TAG_NUMBER_VALID=0"
set "DESKTOPSTUB_TAG_NUMBER=0"
set "TAG_VALUE=%~1"
if /i not "!TAG_VALUE:~0,%DESKTOPSTUB_RELEASE_TAG_PREFIX_LEN%!"=="%DESKTOPSTUB_RELEASE_TAG_PREFIX%" exit /b 0
set "TAG_REST=!TAG_VALUE:~%DESKTOPSTUB_RELEASE_TAG_PREFIX_LEN%!"
if "!TAG_REST!"=="" exit /b 0
if "!TAG_REST:~0,1!"=="-" exit /b 0
set "TAG_NUMBER="
for /f "tokens=1 delims=-" %%M in ("!TAG_REST!") do set "TAG_NUMBER=%%M"
if "!TAG_NUMBER!"=="" exit /b 0
echo(!TAG_NUMBER!| findstr /r "^[0-9][0-9]*$" >nul
if errorlevel 1 exit /b 0
set "PARSED_TAG_NUMBER_TEXT="
for /f "tokens=* delims=0" %%Z in ("!TAG_NUMBER!") do set "PARSED_TAG_NUMBER_TEXT=%%Z"
if not defined PARSED_TAG_NUMBER_TEXT set "PARSED_TAG_NUMBER_TEXT=0"
if not "!PARSED_TAG_NUMBER_TEXT:~5,1!"=="" exit /b 0
set /a PARSED_TAG_NUMBER=!PARSED_TAG_NUMBER_TEXT! 2>nul
if errorlevel 1 exit /b 0
if !PARSED_TAG_NUMBER! LSS 1 exit /b 0
if !PARSED_TAG_NUMBER! GTR 65535 exit /b 0
set "DESKTOPSTUB_TAG_NUMBER_VALID=1"
set "DESKTOPSTUB_TAG_NUMBER=!PARSED_TAG_NUMBER!"
exit /b 0

:StringLength
setlocal EnableDelayedExpansion
set "STRING_LENGTH_VALUE=%~1"
set "STRING_LENGTH_COUNT=0"
:StringLengthLoop
if defined STRING_LENGTH_VALUE (
    set "STRING_LENGTH_VALUE=!STRING_LENGTH_VALUE:~1!"
    set /a STRING_LENGTH_COUNT+=1
    goto StringLengthLoop
)
endlocal & set "%~2=%STRING_LENGTH_COUNT%"
exit /b 0

:ParseDesktopStubVersion
set "RAW_DESKTOPSTUB_VERSION=%~1"
set "VERSION_PART_1="
set "VERSION_PART_2="
set "VERSION_PART_3="
set "VERSION_PART_4="
set "VERSION_PART_EXTRA="
if not defined RAW_DESKTOPSTUB_VERSION goto InvalidDesktopStubVersion
if "!RAW_DESKTOPSTUB_VERSION:~0,1!"=="." goto InvalidDesktopStubVersion
if "!RAW_DESKTOPSTUB_VERSION:~-1!"=="." goto InvalidDesktopStubVersion
if not "!RAW_DESKTOPSTUB_VERSION:..=!"=="!RAW_DESKTOPSTUB_VERSION!" goto InvalidDesktopStubVersion
for /f "tokens=1-5 delims=." %%A in ("%RAW_DESKTOPSTUB_VERSION%") do (
    set "VERSION_PART_1=%%A"
    set "VERSION_PART_2=%%B"
    set "VERSION_PART_3=%%C"
    set "VERSION_PART_4=%%D"
    set "VERSION_PART_EXTRA=%%E"
)
if not "%VERSION_PART_EXTRA%"=="" goto InvalidDesktopStubVersion
call :ValidateDesktopStubVersionPart "%VERSION_PART_1%" || goto InvalidDesktopStubVersion
set "DESKTOPSTUB_VERSION_MAJOR=%DESKTOPSTUB_VERSION_PART%"
call :ValidateDesktopStubVersionPart "%VERSION_PART_2%" || goto InvalidDesktopStubVersion
set "DESKTOPSTUB_VERSION_MINOR=%DESKTOPSTUB_VERSION_PART%"
call :ValidateDesktopStubVersionPart "%VERSION_PART_3%" || goto InvalidDesktopStubVersion
set "DESKTOPSTUB_VERSION_BUILD=%DESKTOPSTUB_VERSION_PART%"
call :ValidateDesktopStubVersionPart "%VERSION_PART_4%" || goto InvalidDesktopStubVersion
set "DESKTOPSTUB_VERSION_REVISION=%DESKTOPSTUB_VERSION_PART%"
set "DESKTOPSTUB_VERSION=%DESKTOPSTUB_VERSION_MAJOR%.%DESKTOPSTUB_VERSION_MINOR%.%DESKTOPSTUB_VERSION_BUILD%.%DESKTOPSTUB_VERSION_REVISION%"
exit /b 0

:InvalidDesktopStubVersion
echo ERROR: DESKTOPSTUB_VERSION must be a four-part AppX/Win32 version with 0-65535 parts: "%RAW_DESKTOPSTUB_VERSION%"
exit /b 1

:ValidateDesktopStubVersionPart
setlocal EnableDelayedExpansion
set "DESKTOPSTUB_VERSION_PART=%~1"
if not defined DESKTOPSTUB_VERSION_PART (
    endlocal
    exit /b 1
)
for /f "delims=0123456789" %%C in ("!DESKTOPSTUB_VERSION_PART!") do (
    endlocal
    exit /b 1
)
set "DESKTOPSTUB_VERSION_PART_TEXT="
for /f "tokens=* delims=0" %%Z in ("!DESKTOPSTUB_VERSION_PART!") do set "DESKTOPSTUB_VERSION_PART_TEXT=%%Z"
if not defined DESKTOPSTUB_VERSION_PART_TEXT set "DESKTOPSTUB_VERSION_PART_TEXT=0"
if not "!DESKTOPSTUB_VERSION_PART_TEXT:~5,1!"=="" (
    endlocal
    exit /b 1
)
set /a DESKTOPSTUB_VERSION_PART=!DESKTOPSTUB_VERSION_PART_TEXT! 2>nul
if errorlevel 1 (
    endlocal
    exit /b 1
)
if !DESKTOPSTUB_VERSION_PART! LSS 0 (
    endlocal
    exit /b 1
)
if !DESKTOPSTUB_VERSION_PART! GTR 65535 (
    endlocal
    exit /b 1
)
for %%V in (!DESKTOPSTUB_VERSION_PART!) do (
    endlocal
    set "DESKTOPSTUB_VERSION_PART=%%V"
)
exit /b 0

@echo off
setlocal EnableExtensions

set "SCRIPT_DIR=%~dp0"
for %%I in ("%SCRIPT_DIR%..\..") do set "REPO=%%~fI"
set "LEGACY=%REPO%\legacy"
set "CSC=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
set "ARTIFACTS=%TEMP%\AIProjects-artifacts-%RANDOM%%RANDOM%.txt"
set "SKIP_LIST=,"
type nul > "%ARTIFACTS%"

:ParseArgs
if "%~1"=="" goto Main
set "ARG=%~1"
if /i "%ARG%"=="--help" goto Help
if /i "%ARG%"=="-h" goto Help
if /i "%ARG%"=="/?" goto Help
if /i "%ARG:~0,6%"=="/skip:" (
  set "SKIP_LIST=%SKIP_LIST%%ARG:~6%,"
) else if /i "%ARG:~0,7%"=="--skip:" (
  set "SKIP_LIST=%SKIP_LIST%%ARG:~7%,"
) else if "%ARG:~0,1%"=="-" (
  echo ERROR: Unrecognized option: %ARG%
  goto Usage
) else if "%ARG:~0,1%"=="/" (
  echo ERROR: Unrecognized option: %ARG%
  goto Usage
) else (
  set "SKIP_LIST=%SKIP_LIST%%~1,"
)
set "SKIP_LIST=%SKIP_LIST: =%"
shift
goto ParseArgs

:Main
where certutil.exe >nul 2>nul
if not "%ERRORLEVEL%"=="0" (
  echo ERROR: certutil.exe is required to create SHA256 files.
  goto Fail
)

set "RUN_REG_NOTIFY_TESTS=0"
call :IsSkippedQuiet AllowContentAboveLock
if "%SKIP_RESULT%"=="0" set "RUN_REG_NOTIFY_TESTS=1"
call :IsSkippedQuiet YourPhoneHideBanner
if "%SKIP_RESULT%"=="0" set "RUN_REG_NOTIFY_TESTS=1"
if "%RUN_REG_NOTIFY_TESTS%"=="1" call :Section "Test shared registry notification service"
if "%RUN_REG_NOTIFY_TESTS%"=="1" call "%REPO%\tools\TestRegistryNotificationServices.cmd"
if not "%ERRORLEVEL%"=="0" goto Fail

set "RUN_LEGACY_UTILITY_TESTS=0"
call :IsSkippedQuiet DNSAutoUpdate
if "%SKIP_RESULT%"=="0" set "RUN_LEGACY_UTILITY_TESTS=1"
call :IsSkippedQuiet PhotoCollage
if "%SKIP_RESULT%"=="0" set "RUN_LEGACY_UTILITY_TESTS=1"
call :IsSkippedQuiet TaskSchedulerMigration
if "%SKIP_RESULT%"=="0" set "RUN_LEGACY_UTILITY_TESTS=1"
if "%RUN_LEGACY_UTILITY_TESTS%"=="1" call :Section "Test legacy utility guardrails"
if "%RUN_LEGACY_UTILITY_TESTS%"=="1" call "%REPO%\tools\TestLegacyUtilities.cmd"
if not "%ERRORLEVEL%"=="0" goto Fail

call :IsSkippedQuiet ChromeProfileCounter
if "%SKIP_RESULT%"=="0" call :Section "Test Chrome profile configuration and engine"
if "%SKIP_RESULT%"=="0" call "%REPO%\tools\TestChromeProfileCounter.cmd"
if not "%ERRORLEVEL%"=="0" goto Fail
call :IsSkippedQuiet YouTubeMusicMigrate
if "%SKIP_RESULT%"=="0" call :Section "Test YouTube Music migration engine"
if "%SKIP_RESULT%"=="0" call "%REPO%\tools\TestYouTubeMusicMigrate.cmd"
if not "%ERRORLEVEL%"=="0" goto Fail
call :IsSkippedQuiet SecureDesktopLauncher
if "%SKIP_RESULT%"=="0" call :Section "Test SecureDesktopLauncher control utility"
if "%SKIP_RESULT%"=="0" call "%REPO%\tools\TestSecureDesktopControl.cmd"
if not "%ERRORLEVEL%"=="0" goto Fail

call :BuildAllowContentAboveLock || goto Fail
call :BuildADBController || goto Fail
call :BuildYourPhoneHideBanner || goto Fail
call :BuildDNSAutoUpdate || goto Fail
call :BuildPhotoCollage || goto Fail
call :BuildChromeProfileCounter || goto Fail
call :BuildYouTubeMusicMigrate || goto Fail
call :BuildDesktopStub || goto Fail
call :BuildCharmTray || goto Fail
call :BuildSecureDesktopLauncher || goto Fail
call :BuildTaskSchedulerMigration || goto Fail
call :WriteChecksums || goto Fail

call :Section "Artifacts"
for /f "usebackq delims=" %%A in ("%ARTIFACTS%") do (
  if not "%%~A"=="" (
    echo %%A
    echo %%A.sha256
  )
)

del /f /q "%ARTIFACTS%" >nul 2>nul
exit /b 0

:BuildAllowContentAboveLock
call :IsSkipped AllowContentAboveLock
if "%SKIP_RESULT%"=="1" exit /b 0
call :Section "Build AllowContentAboveLock"
call :RequireCsc
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
if not exist "%LEGACY%\AllowContentAboveLock\build" mkdir "%LEGACY%\AllowContentAboveLock\build"
call :Run cmd.exe /d /c "%LEGACY%\AllowContentAboveLock\BuildAllowContentAboveLock.cmd"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\AllowContentAboveLock\build\AllowContentAboveLock.exe"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\AllowContentAboveLock\README.md"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\AllowContentAboveLock\AllowContentAboveLock.example.ini"
exit /b %ERRORLEVEL%

:BuildADBController
call :IsSkipped ADBController
if "%SKIP_RESULT%"=="1" exit /b 0
call :Section "Build ADBController"
pushd "%LEGACY%\ADBController" || exit /b 1
call :Run cmd.exe /d /c BuildADBController.cmd check
set "STATUS=%ERRORLEVEL%"
if not "%STATUS%"=="0" (
  popd
  exit /b %STATUS%
)
call :Run cmd.exe /d /c BuildADBController.cmd test-inert
set "STATUS=%ERRORLEVEL%"
if not "%STATUS%"=="0" (
  popd
  exit /b %STATUS%
)
call :Run cmd.exe /d /c BuildADBController.cmd build-only
set "STATUS=%ERRORLEVEL%"
popd
if not "%STATUS%"=="0" exit /b %STATUS%
call :RecordArtifact "%LEGACY%\ADBController\build\ADBController.exe"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\ADBController\README.md"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\ADBController\ADBController.example.ini"
exit /b %ERRORLEVEL%

:BuildYourPhoneHideBanner
call :IsSkipped YourPhoneHideBanner
if "%SKIP_RESULT%"=="1" exit /b 0
call :Section "Build YourPhoneHideBanner"
call :RequireCsc
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
if not exist "%LEGACY%\YourPhoneHideBanner\build" mkdir "%LEGACY%\YourPhoneHideBanner\build"
call :Run cmd.exe /d /c "%LEGACY%\YourPhoneHideBanner\BuildYourPhoneHideBanner.cmd"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\YourPhoneHideBanner\build\YourPhoneHideBanner.exe"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\YourPhoneHideBanner\README.md"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\YourPhoneHideBanner\YourPhoneHideBanner.example.ini"
exit /b %ERRORLEVEL%

:BuildDNSAutoUpdate
call :IsSkipped DNSAutoUpdate
if "%SKIP_RESULT%"=="1" exit /b 0
call :Section "Build DNSAutoUpdate"
pushd "%LEGACY%\DNSAutoUpdate" || exit /b 1
call :Run cmd.exe /d /c BuildDNSAutoUpdate.cmd
set "STATUS=%ERRORLEVEL%"
popd
if not "%STATUS%"=="0" exit /b %STATUS%
call :RecordArtifact "%LEGACY%\DNSAutoUpdate\build\DNSAutoUpdate.exe"
exit /b %ERRORLEVEL%

:BuildPhotoCollage
call :IsSkipped PhotoCollage
if "%SKIP_RESULT%"=="1" exit /b 0
call :Section "Build PhotoCollage"
pushd "%LEGACY%\PhotoCollage" || exit /b 1
call :Run cmd.exe /d /c BuildPhotoCollage.cmd
set "STATUS=%ERRORLEVEL%"
popd
if not "%STATUS%"=="0" exit /b %STATUS%
call :RecordArtifact "%LEGACY%\PhotoCollage\build\PhotoCollage.exe"
exit /b %ERRORLEVEL%

:BuildChromeProfileCounter
call :IsSkipped ChromeProfileCounter
if "%SKIP_RESULT%"=="1" exit /b 0
call :Section "Build ChromeProfileCounter"
pushd "%LEGACY%\ChromeProfileCounter" || exit /b 1
call :Run cmd.exe /d /c BuildChromeProfileCounter.cmd
set "STATUS=%ERRORLEVEL%"
popd
if not "%STATUS%"=="0" exit /b %STATUS%
call :RecordArtifact "%LEGACY%\ChromeProfileCounter\build\ChromeProfileCounter.exe"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\ChromeProfileCounter\build\powershell_native_launcher.ps1"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\ChromeProfileCounter\README.md"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\ChromeProfileCounter\ChromeProfileCounter.example.ini"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\ChromeProfileCounter\ChromeProfileCounter.ps1"
exit /b %ERRORLEVEL%

:BuildYouTubeMusicMigrate
call :IsSkipped YouTubeMusicMigrate
if "%SKIP_RESULT%"=="1" exit /b 0
call :Section "Build YouTubeMusicMigrate"
pushd "%LEGACY%\YouTubeMusicMigrate" || exit /b 1
call :Run cmd.exe /d /c BuildYouTubeMusicMigrate.cmd
set "STATUS=%ERRORLEVEL%"
popd
if not "%STATUS%"=="0" exit /b %STATUS%
call :RecordArtifact "%LEGACY%\YouTubeMusicMigrate\build\YouTubeMusicMigrate.exe"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\YouTubeMusicMigrate\build\youtube_music_worker_bridge.ps1"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\YouTubeMusicMigrate\build\youtube_music_tidy_app.ps1"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\YouTubeMusicMigrate\build\youtube_music_legacy_frontend.ps1"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\YouTubeMusicMigrate\build\powershell_native_launcher.ps1"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\YouTubeMusicMigrate\README.md"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\YouTubeMusicMigrate\YouTubeMusicMigrate.example.ini"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\YouTubeMusicMigrate\youtube_music_tidy.ps1"
exit /b %ERRORLEVEL%

:BuildDesktopStub
call :IsSkipped DesktopStub
if "%SKIP_RESULT%"=="1" exit /b 0
call :Section "Build DesktopStub"
pushd "%REPO%\DesktopStub" || exit /b 1
call :Run cmd.exe /d /c TestDesktopStubSource.cmd
set "STATUS=%ERRORLEVEL%"
if not "%STATUS%"=="0" (
  popd
  exit /b %STATUS%
)
call :Run cmd.exe /d /c BuildDesktopStub.cmd
set "STATUS=%ERRORLEVEL%"
popd
if not "%STATUS%"=="0" exit /b %STATUS%
call :RecordArtifact "%REPO%\DesktopStub\build\DesktopStub.exe"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%REPO%\DesktopStub\build\DesktopStubLiveTileBroker.exe"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%REPO%\DesktopStub\build\DesktopStubTileLauncher.exe"
exit /b %ERRORLEVEL%

:BuildCharmTray
call :IsSkipped CharmTray
if "%SKIP_RESULT%"=="1" exit /b 0
call :Section "Build CharmTray"
pushd "%LEGACY%\CharmTray" || exit /b 1
call :Run cmd.exe /d /c TestCharmTraySource.cmd
set "STATUS=%ERRORLEVEL%"
if not "%STATUS%"=="0" (
  popd
  exit /b %STATUS%
)
call :Run cmd.exe /d /c BuildCharmTray.cmd
set "STATUS=%ERRORLEVEL%"
popd
if not "%STATUS%"=="0" exit /b %STATUS%
call :RecordArtifact "%LEGACY%\CharmTray\build\CharmTray.exe"
exit /b %ERRORLEVEL%

:BuildSecureDesktopLauncher
call :IsSkipped SecureDesktopLauncher
if "%SKIP_RESULT%"=="1" exit /b 0
call :Section "Build SecureDesktopLauncher"
pushd "%LEGACY%\SecureDesktopLauncher" || exit /b 1
call :Run cmd.exe /d /c TestSecureDesktopLauncherSource.cmd
set "STATUS=%ERRORLEVEL%"
if not "%STATUS%"=="0" (
  popd
  exit /b %STATUS%
)
call :Run cmd.exe /d /c build_launcher.cmd
set "STATUS=%ERRORLEVEL%"
if "%STATUS%"=="0" call :Run cmd.exe /d /c build_password_launcher.cmd
if "%STATUS%"=="0" set "STATUS=%ERRORLEVEL%"
if "%STATUS%"=="0" call :Run cmd.exe /d /c build_control.cmd
if "%STATUS%"=="0" set "STATUS=%ERRORLEVEL%"

popd
if not "%STATUS%"=="0" exit /b %STATUS%
call :RecordArtifact "%LEGACY%\SecureDesktopLauncher\build\SecureDesktopLauncher.exe"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\SecureDesktopLauncher\build\SecureDesktopPasswordLauncher.exe"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\SecureDesktopLauncher\build\SecureDesktopLauncherControl.exe"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\SecureDesktopLauncher\SecureDesktopLauncher.example.ini"
if not "%ERRORLEVEL%"=="0" exit /b %ERRORLEVEL%
call :RecordArtifact "%LEGACY%\SecureDesktopLauncher\README.md"
exit /b %ERRORLEVEL%

:BuildTaskSchedulerMigration
call :IsSkipped TaskSchedulerMigration
if "%SKIP_RESULT%"=="1" exit /b 0
call :Section "Build TaskSchedulerMigration"
pushd "%LEGACY%\TaskSchedulerMigration" || exit /b 1
call :Run cmd.exe /d /c BuildTaskSchedulerMigration.cmd
set "STATUS=%ERRORLEVEL%"
popd
if not "%STATUS%"=="0" exit /b %STATUS%
call :RecordArtifact "%LEGACY%\TaskSchedulerMigration\build\TaskSchedulerMigration.exe"
exit /b %ERRORLEVEL%

:WriteChecksums
call :Section "Checksums"
for /f "usebackq delims=" %%A in ("%ARTIFACTS%") do (
  if not "%%~A"=="" call :WriteChecksum "%%A" || exit /b 1
)
exit /b 0

:WriteChecksum
setlocal DisableDelayedExpansion
for %%F in ("%~1") do set "_name=%%~nxF"
set "HASH="
set "HASH_TMP=%TEMP%\AIProjects-hash-%RANDOM%%RANDOM%.txt"
certutil.exe -hashfile "%~1" SHA256 > "%HASH_TMP%" 2>&1
set "CERT_STATUS=%ERRORLEVEL%"
if not "%CERT_STATUS%"=="0" (
  type "%HASH_TMP%"
  del /f /q "%HASH_TMP%" >nul 2>nul
  echo ERROR: certutil.exe failed for "%~1" ^(exit code %CERT_STATUS%^).
  endlocal
  exit /b 1
)
for /f "usebackq tokens=* delims=" %%H in (`findstr /r /c:"^[0-9A-Fa-f][0-9A-Fa-f ]*$" "%HASH_TMP%"`) do (
  if not defined HASH set "HASH=%%H"
)
del /f /q "%HASH_TMP%" >nul 2>nul
if not defined HASH (
  echo ERROR: Could not calculate SHA256 for "%~1".
  endlocal
  exit /b 1
)
set "HASH=%HASH: =%"
if "%HASH:~63,1%"=="" (
  echo ERROR: Invalid SHA256 length for "%~1": "%HASH%".
  endlocal
  exit /b 1
)
if not "%HASH:~64,1%"=="" (
  echo ERROR: Invalid SHA256 length for "%~1": "%HASH%".
  endlocal
  exit /b 1
)
echo(%HASH%| findstr /r /c:"^[0-9A-Fa-f][0-9A-Fa-f]*$" >nul
if errorlevel 1 (
  echo ERROR: Invalid SHA256 characters for "%~1": "%HASH%".
  endlocal
  exit /b 1
)
> "%~1.sha256" echo(%HASH%  %_name%
echo Created "%~1.sha256"
endlocal
exit /b 0

:RecordArtifact
if not exist "%~1" (
  echo ERROR: Release artifact missing: "%~1".
  exit /b 1
)
for %%I in ("%~1") do echo %%~fI>>"%ARTIFACTS%"
exit /b 0

:IsSkipped
call :IsSkippedQuiet "%~1"
if "%SKIP_RESULT%"=="1" echo Skipping %~1.
exit /b 0

:IsSkippedQuiet
set "SKIP_RESULT=0"
echo(%SKIP_LIST% | findstr /i /c:",%~1," >nul && set "SKIP_RESULT=1"
exit /b 0

:Section
echo.
echo ==^> %~1
exit /b 0

:Run
setlocal DisableDelayedExpansion
echo(^> %*
endlocal
%*
exit /b %ERRORLEVEL%

:RequireCsc
if not exist "%CSC%" (
  echo ERROR: C# compiler not found at "%CSC%".
  exit /b 1
)
exit /b 0

:Help
echo Usage: build-windows.cmd [/skip:ProjectKey ^| --skip:ProjectKey ^| ProjectKey]...
del /f /q "%ARTIFACTS%" >nul 2>nul
exit /b 0

:Usage
echo Usage: build-windows.cmd [/skip:ProjectKey ^| --skip:ProjectKey ^| ProjectKey]...
del /f /q "%ARTIFACTS%" >nul 2>nul
exit /b 1

:Fail
set "STATUS=%ERRORLEVEL%"
if "%STATUS%"=="0" set "STATUS=1"
del /f /q "%ARTIFACTS%" >nul 2>nul
echo ERROR: Windows build failed.
exit /b %STATUS%

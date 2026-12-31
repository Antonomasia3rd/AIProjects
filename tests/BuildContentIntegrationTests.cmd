@echo off
setlocal EnableExtensions
set "CONTENT_ROOT=%~dp0.."
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    where cl.exe >nul 2>nul && goto HaveCompiler
)
set "CONTENT_VS="
set "CONTENT_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%CONTENT_VSWHERE%" (
    for /f "usebackq delims=" %%I in (`"%CONTENT_VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "CONTENT_VS=%%I"
)
if defined CONTENT_VS call "%CONTENT_VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
:HaveCompiler
where cl.exe >nul 2>nul
if errorlevel 1 exit /b 1
pushd "%CONTENT_ROOT%" || exit /b 1
set "CONTENT_OUT=build\content-integration"
set "CONTENT_FLAGS=/nologo /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE /fp:precise /bigobj"
if "%CONTENT_OPTIMIZE%"=="1" set "CONTENT_OUT=build\content-integration-optimized"
if "%CONTENT_OPTIMIZE%"=="1" set "CONTENT_FLAGS=%CONTENT_FLAGS% /O2"
if not exist "%CONTENT_OUT%" mkdir "%CONTENT_OUT%" 2>nul
set "CONTENT_NATIVE_LIBS=gdiplus.lib windowscodecs.lib gdi32.lib user32.lib shlwapi.lib shell32.lib ole32.lib uuid.lib comdlg32.lib advapi32.lib winhttp.lib crypt32.lib windowsapp.lib runtimeobject.lib"
if /i "%~1"=="DiscordService" goto DiscordService
if /i "%~1"=="DiscordServiceTests" goto DiscordServiceFixture
if /i "%~1"=="DiscordTileModelTests" goto DiscordTileModel
if /i "%~1"=="DiscordReaderLayoutTests" goto DiscordReaderLayout
if /i "%~1"=="DiscordAccountReaderTests" goto DiscordAccountReader
if /i "%~1"=="DiscordReaderHostTests" goto DiscordReaderHost
if /i "%~1"=="DiscordEditor" goto DiscordEditor
if /i "%~1"=="AsusService" goto AsusService
if /i "%~1"=="HardwareProfileImportTests" goto Hardware
if /i "%~1"=="NowPlayingProfileImportTests" goto NowPlaying
if /i "%~1"=="NotesSourceTests" goto Notes
if /i "%~1"=="SmtcSourceTests" goto Smtc
if /i "%~1"=="WinrtFactoryLifetimeTests" goto WinrtLifetime
if /i "%~1"=="TransparentBackgroundTests" goto Transparent
if /i "%~1"=="AdaptiveTileTextLayoutTests" goto AdaptiveLayout
if /i "%~1"=="AdaptiveTileTextRenderTests" goto AdaptiveRender
if /i "%~1"=="PngCrc32Tests" goto PngCrc
if /i "%~1"=="CaptureAttemptTests" goto CaptureAttempt
if /i "%~1"=="ContentPresetTests" goto ContentPreset
if /i "%~1"=="ContentQueueTests" goto ContentQueue
if /i "%~1"=="SecondaryTileTests" goto SecondaryTiles
if /i "%~1"=="TileVisualAssetsTests" goto TileVisuals
if /i "%~1"=="TileVisualAssetsRenderTests" goto TileVisualRender
if /i "%~1"=="NotesTileRowsTests" goto NoteRows
if /i "%~1"=="MediaTileLayoutTests" goto MediaTileLayout
if /i "%~1"=="GalleryEngineTests" goto GalleryEngine
if /i "%~1"=="GalleryInventoryTests" goto GalleryInventory
if /i "%~1"=="GalleryInventoryNativeTests" goto GalleryInventoryNative
if /i "%~1"=="GalleryRuntimeTests" goto GalleryRuntime
if /i "%~1"=="GalleryTransactionTests" goto GalleryTransaction
if /i "%~1"=="PrayerTimesModelTests" goto PrayerModel
if /i "%~1"=="PrayerTimesSourceTests" goto PrayerSource
if /i "%~1"=="CapsBlinkEngineTests" goto CapsEngine
if /i "%~1"=="TileNotificationPayloadTests" goto TilePayload
if /i "%~1"=="TilePayloadLimitTests" goto TilePayloadLimit
if /i "%~1"=="BoundedCaptureProcessTests" goto BoundedCapture
if /i "%~1"=="DiscordProfileEditTests" goto Discord
if /i "%~1"=="ContentRuntimeTests" goto Runtime
if /i "%~1"=="ContentRevisionHostTests" goto Revisions
if /i "%~1"=="ContentNewSourceHostTests" goto NewSources
if /i "%~1"=="ContentGalleryLifecycleHostTests" goto GalleryLifecycle
if /i "%~1"=="ContentRuntimeNoHardwareTests" goto Unavailable
echo Unknown content fixture stage. This script compiles only.
set "CONTENT_STATUS=2"
goto Done
:DiscordService
cl %CONTENT_FLAGS% /c dependencies\DesktopStub\core\ga_version.cpp /Fo:"%CONTENT_OUT%\GaVersion.obj"
if errorlevel 1 goto Result
cl %CONTENT_FLAGS% /c dependencies\DiscordRPC\service.cpp /Fo:"%CONTENT_OUT%\DiscordService.obj"
goto Result
:DiscordEditor
cl %CONTENT_FLAGS% /WX /c dependencies\DiscordRPC\profile_edit.cpp /Fo:"%CONTENT_OUT%\DiscordEditor.obj"
goto Result
:DiscordServiceFixture
cl %CONTENT_FLAGS% /WX tests\DiscordServiceTests.cpp "%CONTENT_OUT%\DiscordService.obj" /Fe:"%CONTENT_OUT%\DiscordServiceTests.exe" /Fo:"%CONTENT_OUT%\DiscordServiceTests.obj" /link user32.lib shell32.lib shlwapi.lib advapi32.lib ole32.lib uuid.lib winhttp.lib crypt32.lib
goto Result
:DiscordTileModel
cl %CONTENT_FLAGS% /WX tests\DiscordTileModelTests.cpp /Fe:"%CONTENT_OUT%\DiscordTileModelTests.exe" /Fo:"%CONTENT_OUT%\DiscordTileModelTests.obj"
goto Result
:DiscordReaderLayout
cl %CONTENT_FLAGS% /WX tests\DiscordReaderLayoutTests.cpp /Fe:"%CONTENT_OUT%\DiscordReaderLayoutTests.exe" /Fo:"%CONTENT_OUT%\DiscordReaderLayoutTests.obj"
goto Result
:DiscordAccountReader
cl %CONTENT_FLAGS% /WX tests\DiscordAccountReaderTests.cpp "%CONTENT_OUT%\DiscordService.obj" /Fe:"%CONTENT_OUT%\DiscordAccountReaderTests.exe" /Fo:"%CONTENT_OUT%\DiscordAccountReaderTests.obj" /link user32.lib shell32.lib shlwapi.lib advapi32.lib ole32.lib uuid.lib winhttp.lib crypt32.lib
goto Result
:DiscordReaderHost
cl %CONTENT_FLAGS% DesktopStub\tools\DiscordReaderHostTests.cpp "%CONTENT_OUT%\GaVersion.obj" "%CONTENT_OUT%\DiscordService.obj" "%CONTENT_OUT%\DiscordEditor.obj" "%CONTENT_OUT%\AsusService.obj" /Fe:"%CONTENT_OUT%\DiscordReaderHostTests.exe" /Fo:"%CONTENT_OUT%\DiscordReaderHostTests.obj" /link %CONTENT_NATIVE_LIBS%
goto Result
:AsusService
cl %CONTENT_FLAGS% /WX /DAIP_ASUS_NO_NATIVE_BACKEND /c dependencies\asusblink\service.cpp /Fo:"%CONTENT_OUT%\AsusService.obj"
goto Result
:Hardware
cl %CONTENT_FLAGS% /WX tests\HardwareProfileImportTests.cpp /Fe:"%CONTENT_OUT%\HardwareProfileImportTests.exe" /Fo:"%CONTENT_OUT%\HardwareProfileImportTests.obj" /link user32.lib shell32.lib shlwapi.lib advapi32.lib
goto Result
:NowPlaying
cl %CONTENT_FLAGS% /WX tests\NowPlayingProfileImportTests.cpp /Fe:"%CONTENT_OUT%\NowPlayingProfileImportTests.exe" /Fo:"%CONTENT_OUT%\NowPlayingProfileImportTests.obj" /link user32.lib shell32.lib shlwapi.lib advapi32.lib
goto Result
:Notes
cl %CONTENT_FLAGS% /WX tests\NotesSourceTests.cpp /Fe:"%CONTENT_OUT%\NotesSourceTests.exe" /Fo:"%CONTENT_OUT%\NotesSourceTests.obj" /link winhttp.lib advapi32.lib
goto Result
:Smtc
cl %CONTENT_FLAGS% tests\SmtcSourceTests.cpp /Fe:"%CONTENT_OUT%\SmtcSourceTests.exe" /Fo:"%CONTENT_OUT%\SmtcSourceTests.obj" /link windowscodecs.lib advapi32.lib windowsapp.lib runtimeobject.lib ole32.lib
goto Result
:WinrtLifetime
cl %CONTENT_FLAGS% /WX tests\WinrtFactoryLifetimeTests.cpp /Fe:"%CONTENT_OUT%\WinrtFactoryLifetimeTests.exe" /Fo:"%CONTENT_OUT%\WinrtFactoryLifetimeTests.obj" /link windowsapp.lib runtimeobject.lib ole32.lib
goto Result
:Transparent
call tests\BuildTransparentBackgroundTests.cmd
goto Result
:AdaptiveLayout
call tests\BuildAdaptiveTileTextTests.cmd Layout
goto Result
:AdaptiveRender
call tests\BuildAdaptiveTileTextTests.cmd Render
goto Result
:PngCrc
cl %CONTENT_FLAGS% /WX tests\PngCrc32Tests.cpp /Fe:"%CONTENT_OUT%\PngCrc32Tests.exe" /Fo:"%CONTENT_OUT%\PngCrc32Tests.obj"
goto Result
:CaptureAttempt
cl %CONTENT_FLAGS% /WX tests\CaptureAttemptTests.cpp /Fe:"%CONTENT_OUT%\CaptureAttemptTests.exe" /Fo:"%CONTENT_OUT%\CaptureAttemptTests.obj"
goto Result
:ContentPreset
cl %CONTENT_FLAGS% /WX tests\ContentPresetTests.cpp /Fe:"%CONTENT_OUT%\ContentPresetTests.exe" /Fo:"%CONTENT_OUT%\ContentPresetTests.obj"
goto Result
:ContentQueue
cl %CONTENT_FLAGS% /WX tests\ContentQueueTests.cpp /Fe:"%CONTENT_OUT%\ContentQueueTests.exe" /Fo:"%CONTENT_OUT%\ContentQueueTests.obj"
goto Result
:SecondaryTiles
cl %CONTENT_FLAGS% /WX tests\SecondaryTileTests.cpp /Fe:"%CONTENT_OUT%\SecondaryTileTests.exe" /Fo:"%CONTENT_OUT%\SecondaryTileTests.obj"
goto Result
:TilePayload
cl %CONTENT_FLAGS% /WX tests\TileNotificationPayloadTests.cpp /Fe:"%CONTENT_OUT%\TileNotificationPayloadTests.exe" /Fo:"%CONTENT_OUT%\TileNotificationPayloadTests.obj"
goto Result
:TilePayloadLimit
cl %CONTENT_FLAGS% /WX tests\TilePayloadLimitTests.cpp /Fe:"%CONTENT_OUT%\TilePayloadLimitTests.exe" /Fo:"%CONTENT_OUT%\TilePayloadLimitTests.obj"
goto Result
:TileVisuals
cl %CONTENT_FLAGS% /WX tests\TileVisualAssetsTests.cpp /Fe:"%CONTENT_OUT%\TileVisualAssetsTests.exe" /Fo:"%CONTENT_OUT%\TileVisualAssetsTests.obj"
goto Result
:NoteRows
cl %CONTENT_FLAGS% /WX tests\NotesTileRowsTests.cpp /Fe:"%CONTENT_OUT%\NotesTileRowsTests.exe" /Fo:"%CONTENT_OUT%\NotesTileRowsTests.obj"
goto Result
:MediaTileLayout
cl %CONTENT_FLAGS% /WX tests\MediaTileLayoutTests.cpp /Fe:"%CONTENT_OUT%\MediaTileLayoutTests.exe" /Fo:"%CONTENT_OUT%\MediaTileLayoutTests.obj"
goto Result
:GalleryEngine
cl %CONTENT_FLAGS% /WX tests\GalleryEngineTests.cpp /Fe:"%CONTENT_OUT%\GalleryEngineTests.exe" /Fo:"%CONTENT_OUT%\GalleryEngineTests.obj"
goto Result
:GalleryInventory
cl %CONTENT_FLAGS% /WX tests\GalleryInventoryTests.cpp /Fe:"%CONTENT_OUT%\GalleryInventoryTests.exe" /Fo:"%CONTENT_OUT%\GalleryInventoryTests.obj"
goto Result
:GalleryInventoryNative
cl %CONTENT_FLAGS% /WX tests\GalleryInventoryNativeTests.cpp /Fe:"%CONTENT_OUT%\GalleryInventoryNativeTests.exe" /Fo:"%CONTENT_OUT%\GalleryInventoryNativeTests.obj" /link windowscodecs.lib ole32.lib advapi32.lib shell32.lib
goto Result
:GalleryRuntime
cl %CONTENT_FLAGS% /WX tests\GalleryRuntimeTests.cpp /Fe:"%CONTENT_OUT%\GalleryRuntimeTests.exe" /Fo:"%CONTENT_OUT%\GalleryRuntimeTests.obj"
goto Result
:GalleryTransaction
cl %CONTENT_FLAGS% /WX tests\GalleryTransactionTests.cpp /Fe:"%CONTENT_OUT%\GalleryTransactionTests.exe" /Fo:"%CONTENT_OUT%\GalleryTransactionTests.obj"
goto Result
:PrayerModel
cl %CONTENT_FLAGS% /WX tests\PrayerTimesModelTests.cpp /Fe:"%CONTENT_OUT%\PrayerTimesModelTests.exe" /Fo:"%CONTENT_OUT%\PrayerTimesModelTests.obj"
goto Result
:PrayerSource
cl %CONTENT_FLAGS% /WX tests\PrayerTimesSourceTests.cpp /Fe:"%CONTENT_OUT%\PrayerTimesSourceTests.exe" /Fo:"%CONTENT_OUT%\PrayerTimesSourceTests.obj" /link winhttp.lib advapi32.lib
goto Result
:TileVisualRender
cl %CONTENT_FLAGS% tests\TileVisualAssetsRenderTests.cpp /Fe:"%CONTENT_OUT%\TileVisualAssetsRenderTests.exe" /Fo:"%CONTENT_OUT%\TileVisualAssetsRenderTests.obj" /link gdiplus.lib gdi32.lib user32.lib shell32.lib shlwapi.lib advapi32.lib
goto Result
:CapsEngine
cl %CONTENT_FLAGS% /WX tests\CapsBlinkEngineTests.cpp /Fe:"%CONTENT_OUT%\CapsBlinkEngineTests.exe" /Fo:"%CONTENT_OUT%\CapsBlinkEngineTests.obj"
goto Result
:BoundedCapture
cl %CONTENT_FLAGS% /WX tests\BoundedCaptureProcessTests.cpp /Fe:"%CONTENT_OUT%\BoundedCaptureProcessTests.exe" /Fo:"%CONTENT_OUT%\BoundedCaptureProcessTests.obj" /link user32.lib shell32.lib shlwapi.lib advapi32.lib ole32.lib uuid.lib crypt32.lib
goto Result
:Discord
cl %CONTENT_FLAGS% /WX tests\DiscordProfileEditTests.cpp "%CONTENT_OUT%\DiscordService.obj" "%CONTENT_OUT%\DiscordEditor.obj" /Fe:"%CONTENT_OUT%\DiscordProfileEditTests.exe" /Fo:"%CONTENT_OUT%\DiscordProfileEditTests.obj" /link user32.lib shell32.lib shlwapi.lib advapi32.lib ole32.lib uuid.lib winhttp.lib crypt32.lib
goto Result
:Runtime
cl %CONTENT_FLAGS% DesktopStub\tools\ContentRuntimeTests.cpp "%CONTENT_OUT%\GaVersion.obj" "%CONTENT_OUT%\DiscordService.obj" "%CONTENT_OUT%\DiscordEditor.obj" "%CONTENT_OUT%\AsusService.obj" /Fe:"%CONTENT_OUT%\ContentRuntimeTests.exe" /Fo:"%CONTENT_OUT%\ContentRuntimeTests.obj" /link %CONTENT_NATIVE_LIBS%
goto Result
:Revisions
cl %CONTENT_FLAGS% DesktopStub\tools\ContentRevisionHostTests.cpp "%CONTENT_OUT%\GaVersion.obj" "%CONTENT_OUT%\DiscordService.obj" "%CONTENT_OUT%\DiscordEditor.obj" "%CONTENT_OUT%\AsusService.obj" /Fe:"%CONTENT_OUT%\ContentRevisionHostTests.exe" /Fo:"%CONTENT_OUT%\ContentRevisionHostTests.obj" /link %CONTENT_NATIVE_LIBS%
goto Result
:GalleryLifecycle
cl %CONTENT_FLAGS% DesktopStub\tools\ContentGalleryLifecycleHostTests.cpp "%CONTENT_OUT%\GaVersion.obj" "%CONTENT_OUT%\DiscordService.obj" "%CONTENT_OUT%\DiscordEditor.obj" "%CONTENT_OUT%\AsusService.obj" /Fe:"%CONTENT_OUT%\ContentGalleryLifecycleHostTests.exe" /Fo:"%CONTENT_OUT%\ContentGalleryLifecycleHostTests.obj" /link %CONTENT_NATIVE_LIBS%
goto Result
:NewSources
cl %CONTENT_FLAGS% DesktopStub\tools\ContentNewSourceHostTests.cpp "%CONTENT_OUT%\GaVersion.obj" "%CONTENT_OUT%\DiscordService.obj" "%CONTENT_OUT%\DiscordEditor.obj" "%CONTENT_OUT%\AsusService.obj" /Fe:"%CONTENT_OUT%\ContentNewSourceHostTests.exe" /Fo:"%CONTENT_OUT%\ContentNewSourceHostTests.obj" /link %CONTENT_NATIVE_LIBS%
goto Result
:Unavailable
cl %CONTENT_FLAGS% DesktopStub\tools\ContentRuntimeNoHardwareTests.cpp "%CONTENT_OUT%\GaVersion.obj" "%CONTENT_OUT%\DiscordService.obj" "%CONTENT_OUT%\DiscordEditor.obj" /Fe:"%CONTENT_OUT%\ContentRuntimeNoHardwareTests.exe" /Fo:"%CONTENT_OUT%\ContentRuntimeNoHardwareTests.obj" /link %CONTENT_NATIVE_LIBS%
goto Result
:Result
set "CONTENT_STATUS=%ERRORLEVEL%"
:Done
popd
exit /b %CONTENT_STATUS%

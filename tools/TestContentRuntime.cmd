@echo off
setlocal EnableExtensions
set "TEST_ROOT=%~dp0.."
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" exit /b 1
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "TEST_VS=%%I"
if not defined TEST_VS exit /b 1
call "%TEST_VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b %ERRORLEVEL%
pushd "%TEST_ROOT%" || exit /b 1
if not exist build mkdir build
cl /nologo /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE /c dependencies\DesktopStub\core\ga_version.cpp /Fo:build\ContentRuntimeGaVersion.obj
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
cl /nologo /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE /c dependencies\DiscordRPC\service.cpp /Fo:build\ContentRuntimeDiscordService.obj
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
cl /nologo /utf-8 /std:c++17 /EHsc /W4 /WX /DUNICODE /D_UNICODE /c dependencies\DiscordRPC\profile_edit.cpp /Fo:build\ContentRuntimeDiscordProfileEdit.obj
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
rem Compile the real host with raw hardware providers omitted. This fixture only
rem checks provider/tray compatibility; it never enters DesktopStub's app path.
cl /nologo /bigobj /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE DesktopStub\tools\ContentRuntimeNoHardwareTests.cpp build\ContentRuntimeGaVersion.obj build\ContentRuntimeDiscordService.obj build\ContentRuntimeDiscordProfileEdit.obj /Fe:build\ContentRuntimeNoHardwareTests.exe /Fo:build\ContentRuntimeNoHardwareTests.obj /link gdiplus.lib windowscodecs.lib gdi32.lib user32.lib shlwapi.lib shell32.lib ole32.lib uuid.lib comdlg32.lib advapi32.lib winhttp.lib crypt32.lib windowsapp.lib runtimeobject.lib
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
build\ContentRuntimeNoHardwareTests.exe
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
cl /nologo /utf-8 /std:c++17 /EHsc /W4 /DAIP_ASUS_NO_NATIVE_BACKEND /c dependencies\asusblink\service.cpp /Fo:build\ContentRuntimeAsusService.obj
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
cl /nologo /bigobj /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE DesktopStub\tools\ContentRuntimeTests.cpp build\ContentRuntimeGaVersion.obj build\ContentRuntimeDiscordService.obj build\ContentRuntimeDiscordProfileEdit.obj build\ContentRuntimeAsusService.obj /Fe:build\ContentRuntimeTests.exe /Fo:build\ContentRuntimeTests.obj /link gdiplus.lib windowscodecs.lib gdi32.lib user32.lib shlwapi.lib shell32.lib ole32.lib uuid.lib comdlg32.lib advapi32.lib winhttp.lib crypt32.lib windowsapp.lib runtimeobject.lib
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
build\ContentRuntimeTests.exe
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
cl /nologo /bigobj /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE DesktopStub\tools\ContentRevisionHostTests.cpp build\ContentRuntimeGaVersion.obj build\ContentRuntimeDiscordService.obj build\ContentRuntimeDiscordProfileEdit.obj build\ContentRuntimeAsusService.obj /Fe:build\ContentRevisionHostTests.exe /Fo:build\ContentRevisionHostTests.obj /link gdiplus.lib windowscodecs.lib gdi32.lib user32.lib shlwapi.lib shell32.lib ole32.lib uuid.lib comdlg32.lib advapi32.lib winhttp.lib crypt32.lib windowsapp.lib runtimeobject.lib
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
build\ContentRevisionHostTests.exe
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
cl /nologo /bigobj /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE DesktopStub\tools\ContentGalleryLifecycleHostTests.cpp build\ContentRuntimeGaVersion.obj build\ContentRuntimeDiscordService.obj build\ContentRuntimeDiscordProfileEdit.obj build\ContentRuntimeAsusService.obj /Fe:build\ContentGalleryLifecycleHostTests.exe /Fo:build\ContentGalleryLifecycleHostTests.obj /link gdiplus.lib windowscodecs.lib gdi32.lib user32.lib shlwapi.lib shell32.lib ole32.lib uuid.lib comdlg32.lib advapi32.lib winhttp.lib crypt32.lib windowsapp.lib runtimeobject.lib
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
build\ContentGalleryLifecycleHostTests.exe
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
cl /nologo /bigobj /utf-8 /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE DesktopStub\tools\ContentNewSourceHostTests.cpp build\ContentRuntimeGaVersion.obj build\ContentRuntimeDiscordService.obj build\ContentRuntimeDiscordProfileEdit.obj build\ContentRuntimeAsusService.obj /Fe:build\ContentNewSourceHostTests.exe /Fo:build\ContentNewSourceHostTests.obj /link gdiplus.lib windowscodecs.lib gdi32.lib user32.lib shlwapi.lib shell32.lib ole32.lib uuid.lib comdlg32.lib advapi32.lib winhttp.lib crypt32.lib windowsapp.lib runtimeobject.lib
set "TEST_STATUS=%ERRORLEVEL%"
if not "%TEST_STATUS%"=="0" goto Done
build\ContentNewSourceHostTests.exe
set "TEST_STATUS=%ERRORLEVEL%"
:Done
popd
exit /b %TEST_STATUS%

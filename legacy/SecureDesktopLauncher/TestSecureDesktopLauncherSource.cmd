@echo off
setlocal EnableExtensions

set "ROOT=%~dp0"
set "VCVARS="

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

if not defined VCVARS goto FindCompilerOnPath
call "%VCVARS%" >nul
if errorlevel 1 exit /b %errorlevel%
goto HaveCompiler

:FindCompilerOnPath

where cl.exe >nul 2>nul
if not errorlevel 1 goto HaveCompiler
echo ERROR: cl.exe not found. Install Visual Studio Build Tools with the C++ workload.
exit /b 1

:HaveCompiler
pushd "%ROOT%" || exit /b 1
if not exist "build" mkdir "build"
if errorlevel 1 (
  popd
  exit /b %ERRORLEVEL%
)
if not exist "build\obj" mkdir "build\obj"
if errorlevel 1 (
  popd
  exit /b %ERRORLEVEL%
)

cl /nologo /std:c++17 /EHsc /W4 /WX /DUNICODE /D_UNICODE tools\SecureDesktopLauncherSourceCheck.cpp /Fe:build\SecureDesktopLauncherSourceCheck.exe /Fo:build\obj\SecureDesktopLauncherSourceCheck.obj
set "STATUS=%ERRORLEVEL%"
if not "%STATUS%"=="0" (
  popd
  exit /b %STATUS%
)

build\SecureDesktopLauncherSourceCheck.exe %*
set "STATUS=%ERRORLEVEL%"
if not "%STATUS%"=="0" (
  popd
  exit /b %STATUS%
)

cl /nologo /std:c++17 /EHsc /W4 /WX /DUNICODE /D_UNICODE tools\SecureDesktopPrivilegedPathTests.cpp /Fe:build\SecureDesktopPrivilegedPathTests.exe /Fo:build\obj\SecureDesktopPrivilegedPathTests.obj
set "STATUS=%ERRORLEVEL%"
if not "%STATUS%"=="0" (
  popd
  exit /b %STATUS%
)

build\SecureDesktopPrivilegedPathTests.exe
set "STATUS=%ERRORLEVEL%"
popd
exit /b %STATUS%

@echo off
setlocal EnableExtensions

set "ROOT=%~dp0.."
if "%~1"=="" (
    set "OUT=%CD%\AIProjects-source.zip"
) else (
    set "OUT=%~f1"
)

pushd "%ROOT%" || exit /b 1

git rev-parse --is-inside-work-tree >nul 2>nul
if errorlevel 1 (
    echo ERROR: ExportSourceOnly.cmd must run inside a Git working tree.
    popd
    exit /b 1
)

set "DIRTY_TREE=0"
for /f "usebackq delims=" %%S in (`git status --porcelain`) do (
    set "DIRTY_TREE=1"
)
if "%DIRTY_TREE%"=="1" (
    echo WARNING: Working tree has uncommitted or untracked changes; git archive exports committed HEAD only.
)

git archive --format=zip --output "%OUT%" HEAD
set "STATUS=%ERRORLEVEL%"
if "%STATUS%"=="0" echo Wrote source-only archive: "%OUT%"
popd
exit /b %STATUS%

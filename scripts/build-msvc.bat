@echo off
rem ---------------------------------------------------------------------------
rem build-msvc.bat -- thin wrapper around build-msvc.ps1.
rem
rem cl.exe is invoked directly (no CMake). Output goes to build\msvc-x64\.
rem
rem Usage:
rem   scripts\build-msvc.bat              release build
rem   scripts\build-msvc.bat debug        debug build
rem   scripts\build-msvc.bat release test  release build, then run the tests
rem ---------------------------------------------------------------------------
setlocal

set "SCRIPT_DIR=%~dp0"
set "CONFIG=release"
set "RUN_TESTS="

if /i "%~1"=="debug"   set "CONFIG=debug"
if /i "%~1"=="release" set "CONFIG=release"
if /i "%~2"=="test"    set "RUN_TESTS=-RunTests"
if /i "%~1"=="test"    set "RUN_TESTS=-RunTests"

where powershell >nul 2>&1
if errorlevel 1 (
    echo error: powershell not found in PATH
    exit /b 3
)

powershell -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT_DIR%build-msvc.ps1" -Config %CONFIG% %RUN_TESTS%
exit /b %ERRORLEVEL%

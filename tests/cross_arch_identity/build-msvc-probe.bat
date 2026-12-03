@echo off
rem build-msvc-probe.bat -- build the cross-architecture identity probe with
rem MSVC and print its per-family digests.
rem
rem Called by scripts/cross-arch-identity.sh.  The three qemu configurations in
rem that script vary the ARCHITECTURE; this one varies the COMPILER while staying
rem on x86-64, so a cl.exe-specific miscompile (different inlining, different
rem constant folding, a struct layout difference) is caught.  Those would not
rem appear in any architecture comparison.
rem
rem Output: the nine "name <16 hex digits>" digest lines on stdout.
setlocal
rem Locate vcvars64.bat instead of hardcoding one install: the library is built
rem by scripts/build-msvc.ps1, which discovers it through vswhere, and the probe
rem must use a compiler from the same family or a CRT/flag mismatch breaks the
rem link.  Paths are probed directly rather than through vswhere because the
rem parentheses in %ProgramFiles(x86)% are not safe inside a for /f command.
set "VCVARS="
if exist "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS (
    echo error: vcvars64.bat not found
    exit /b 3
)
call "%VCVARS%" >nul 2>&1
if errorlevel 1 (
    echo error: vcvars64.bat failed: %VCVARS%
    exit /b 3
)

rem Resolve the repository root from this script's location so the probe can be
rem built from any working directory.
set "HERE=%~dp0"
pushd "%HERE%..\.." >nul
set "ROOT=%CD%"

if not exist "build\msvc-x64\aead.lib" (
    echo error: build\msvc-x64\aead.lib missing; run scripts\build-msvc.ps1 first
    popd >nul
    exit /b 4
)

rem /MD is required: build/msvc-x64/aead.lib is compiled with /MD (see
rem scripts/build-msvc.ps1).  Linking a probe without it selects the static CRT
rem while the library references getenv through the DLL import __imp_getenv, so
rem the link fails with LNK2019/LNK2001.
cl /nologo /W4 /WX /std:c11 /O2 /MD /DNDEBUG /D_CRT_SECURE_NO_WARNINGS ^
   /DAEAD_ARCH_X86_64=1 /DAEAD_TESTING=1 ^
   /Iinclude /Isrc\core /Isrc\soft /Isrc\modes /Isrc\aead /Isrc\api /Isrc\x86 ^
   tests\cross_arch_identity\cross_arch_identity.c ^
   tests\harness\backend_log.c ^
   build\msvc-x64\aead.lib ^
   /Fe:.opencode\tmp\crossarch_msvc.exe ^
   > .opencode\tmp\crossarch_msvc_build.log 2>&1
if errorlevel 1 (
    echo COMPILE FAILED
    type .opencode\tmp\crossarch_msvc_build.log
    popd >nul
    exit /b 1
)

.\.opencode\tmp\crossarch_msvc.exe
set RC=%ERRORLEVEL%
popd >nul
exit /b %RC%

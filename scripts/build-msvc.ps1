# build-msvc.ps1 -- build the library and tests with cl.exe directly (no CMake).
#
# Usage (from F:\AEAD or anywhere):
#   powershell -ExecutionPolicy Bypass -File scripts\build-msvc.ps1
#   powershell -ExecutionPolicy Bypass -File scripts\build-msvc.ps1 -Config Debug
#   powershell -ExecutionPolicy Bypass -File scripts\build-msvc.ps1 -RunTests
#
# Output:
#   build\msvc-x64\obj\*.obj      object files
#   build\msvc-x64\aead.lib       static library
#   build\msvc-x64\test_smoke.exe
#   build\msvc-x64\test_harness_selftest.exe
#   build\msvc-x64\build.log      full compiler output
#   build\msvc-x64\build.cmd      the generated compile script (inspectable)
#
# Flags: /W4 /WX (warnings are errors). C sources use /std:c11 -- cl.exe has no
# /std:c99; c11 is the closest supported mode and accepts every C99 construct
# used here. /permissive- is a C++ switch and is never applied to C files.
#
# The script locates vcvars64.bat through vswhere when available, otherwise it
# falls back to the known Enterprise/Professional/Community/BuildTools paths.

[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Config = 'Release',

    [switch]$RunTests,

    [switch]$Clean,

    [string]$OutDir = '',

    # Repository root. Defaults to the parent of this script. Pass an explicit
    # Windows path when invoking from WSL, where $PSScriptRoot is a /mnt/... path
    # that cl.exe cannot use.
    [string]$Root = ''
)

$ErrorActionPreference = 'Stop'

if ([string]::IsNullOrEmpty($Root)) {
    $Root = Split-Path -Parent $PSScriptRoot
}
if (-not (Test-Path -LiteralPath $Root)) {
    Write-Host "error: repository root not found: $Root" -ForegroundColor Red
    exit 2
}
if ([string]::IsNullOrEmpty($OutDir)) {
    $OutDir = Join-Path $Root 'build\msvc-x64'
}
$ObjDir = Join-Path $OutDir 'obj'
$LogFile = Join-Path $OutDir 'build.log'
$BuildCmd = Join-Path $OutDir 'build.cmd'

function Write-Step([string]$msg) {
    Write-Host "== $msg"
}

function Fail([string]$msg) {
    Write-Host "error: $msg" -ForegroundColor Red
    exit 1
}

function Quote([string]$s) {
    if ($s -match '[\s"]') { return '"' + ($s -replace '"', '\"') + '"' }
    return $s
}

# ---------------------------------------------------------------------------
# Locate vcvars64.bat
# ---------------------------------------------------------------------------
function Find-VcVars {
    $pf86 = ${env:ProgramFiles(x86)}
    if ($pf86) {
        $vswhere = Join-Path $pf86 'Microsoft Visual Studio\Installer\vswhere.exe'
        if (Test-Path -LiteralPath $vswhere) {
            $installPath = & $vswhere -latest -products * `
                -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
                -property installationPath 2>$null
            if ($installPath) {
                $candidate = Join-Path $installPath 'VC\Auxiliary\Build\vcvars64.bat'
                if (Test-Path -LiteralPath $candidate) { return $candidate }
            }
        }
    }

    $fallbacks = @(
        'C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
    )
    foreach ($p in $fallbacks) {
        if (Test-Path -LiteralPath $p) { return $p }
    }
    return $null
}

# ---------------------------------------------------------------------------
# Source discovery (mirrors the CMake GLOB layout)
# ---------------------------------------------------------------------------
function Get-CSources([string]$dir) {
    if (-not (Test-Path -LiteralPath $dir)) { return @() }
    return @(Get-ChildItem -LiteralPath $dir -Filter '*.c' -File -ErrorAction SilentlyContinue |
             Sort-Object FullName | ForEach-Object { $_.FullName })
}

# ---------------------------------------------------------------------------
# Per-file architecture flags (mirrors cmake/msvc_arch_props.cmake)
# ---------------------------------------------------------------------------
function Get-ArchFlags([string]$file) {
    $name = [System.IO.Path]::GetFileName($file)
    if ($name -match '_avx512\.c$')   { return @('/arch:AVX512', '/D__AVX512__=1', '/D__AVX2__=1') }
    if ($name -match '_vaes\.c$')     { return @('/arch:AVX2', '/D__VAES__=1', '/D__AVX2__=1') }
    if ($name -match '_avx2\.c$')     { return @('/arch:AVX2', '/D__AVX2__=1') }
    if ($name -match '_gfni\.c$')     { return @('/arch:AVX2', '/D__GFNI__=1', '/D__AVX2__=1') }
    if ($name -match '_shani\.c$')    { return @('/D__SHA__=1') }
    if ($name -match '_pclmul\.c$')   { return @('/D__PCLMUL__=1') }
    if ($name -match '^aesni_.*\.c$') { return @('/D__AESNI__=1') }
    return @()
}

# ---------------------------------------------------------------------------
# Prepare output
# ---------------------------------------------------------------------------
$vcvars = Find-VcVars
if (-not $vcvars) {
    Fail @"
vcvars64.bat was not found.
Install Visual Studio 2022 with the 'Desktop development with C++' workload,
or run this script from a Developer PowerShell prompt.
"@
}

if ($Clean -and (Test-Path -LiteralPath $OutDir)) {
    Write-Step "cleaning $OutDir"
    Remove-Item -LiteralPath $OutDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $ObjDir | Out-Null

Write-Step "vcvars: $vcvars"
Write-Step "config: $Config"
Write-Step "output: $OutDir"

# ---------------------------------------------------------------------------
# Source lists
# ---------------------------------------------------------------------------
$libSources = @()
foreach ($sub in @('core', 'soft', 'modes', 'aead', 'x86')) {
    $libSources += Get-CSources (Join-Path $Root "src\$sub")
}
# ARM sources are only compiled when targeting ARM64; MSVC x64 builds skip them.

if ($libSources.Count -eq 0) {
    $placeholder = Join-Path $Root 'src\core\aead_placeholder.c'
    if (-not (Test-Path -LiteralPath $placeholder)) {
        Fail 'no C sources found and src\core\aead_placeholder.c is missing'
    }
    $libSources = @($placeholder)
}

$harnessSources = @(
    (Join-Path $Root 'tests\harness\runner.c'),
    (Join-Path $Root 'tests\harness\hexio.c'),
    (Join-Path $Root 'tests\harness\backend_log.c')
) | Where-Object { Test-Path -LiteralPath $_ }

# Portable-C algorithm tests.
#
# Why these exist: the MSVC target originally built only test_smoke,
# test_harness_selftest and test_cxx_link, which prove that cl.exe can COMPILE
# the library and that it links -- not that the compiled code is CORRECT.  A
# miscompile or a code-path difference specific to cl.exe would have gone
# unnoticed.  These run real KAT and differential vectors through the
# MSVC-compiled library.
#
# Selection rule: portable C only (no x86 intrinsics, no inline asm, no
# OpenSSL).  The accelerated kernels are covered by the gcc/clang runs on the
# same machine; what MSVC needs to prove is that the portable core behaves
# identically when compiled by cl.exe.
$portableTests = @(
    'tests\soft\test_aes_soft.c',
    'tests\soft\test_sm4_soft.c',
    'tests\soft\test_chacha_soft.c',
    'tests\soft\test_ghash_soft.c',
    'tests\soft\test_cmac_soft.c',
    'tests\soft\test_sha256_soft.c',
    'tests\modes\test_modes.c',
    'tests\aead\test_aead_gcm.c',
    'tests\aead\test_aead_ccm.c',
    'tests\aead\test_aead_eax.c',
    'tests\aead\test_aead_ocb.c',
    'tests\aead\test_aead_siv.c',
    'tests\aead\test_aead_gcm_siv.c',
    'tests\aead\test_backend_reachability.c',
    'tests\api\test_api_block.c',
    'tests\api\test_api_chacha20.c',
    'tests\api\test_api_poly1305.c',
    'tests\api\test_api_xts.c',
    'tests\digest\test_digest_kat.c',
    'tests\digest\test_digest_segment.c',
    'tests\digest\test_blake2s_bulk.c',
    'tests\digest\test_digest_xof.c',
    'tests\pq\test_mlkem.c',
    'tests\pq\test_mldsa.c',
    'tests\aead\test_aead_failure_hygiene.c'
)

$testSources = @(
    [pscustomobject]@{ Name = 'test_smoke'; Src = (Join-Path $Root 'tests\smoke\test_smoke.c') },
    [pscustomobject]@{ Name = 'test_harness_selftest'; Src = (Join-Path $Root 'tests\selftest\test_harness_selftest.c') }
)
foreach ($rel in $portableTests) {
    $full = Join-Path $Root $rel
    if (Test-Path -LiteralPath $full) {
        $name = [System.IO.Path]::GetFileNameWithoutExtension($full)
        $testSources += [pscustomobject]@{ Name = $name; Src = $full }
    } else {
        Write-Step ("skipping absent test: " + $rel)
    }
}
$testSources = $testSources | Where-Object { Test-Path -LiteralPath $_.Src }

# Optional C++11 wrapper check (cl.exe has no /std:c++11; its default mode is
# C++14, which is a superset of the C++11 code the wrapper requires).
$cxxTest = Join-Path $Root 'tests\cxx\test_cxx_link.cpp'
if (Test-Path -LiteralPath $cxxTest) {
    $testSources += [pscustomobject]@{ Name = 'test_cxx_link'; Src = $cxxTest; Cxx = $true }
}

if ($testSources.Count -eq 0) { Fail 'no test sources found' }

# ---------------------------------------------------------------------------
# Compiler flags
# ---------------------------------------------------------------------------
# /permissive- is a C++ switch: it is deliberately absent from this C-only set.
$cFlags = @('/nologo', '/W4', '/WX', '/std:c11', '/Zc:preprocessor')

# /MDd is required alongside /D_DEBUG: the C++ standard library switches to its
# checked allocators when _DEBUG is defined, and those reference _CrtDbgReport,
# which only the debug CRT (ucrtd/msvcprtd) provides.  Linking a /D_DEBUG object
# against the release CRT fails with LNK2019 on that symbol.
$optFlags = if ($Config -eq 'Debug') {
    @('/Od', '/Zi', '/RTC1', '/MDd', '/D_DEBUG', '/D_CRT_SECURE_NO_WARNINGS')
} else {
    @('/O2', '/MD', '/DNDEBUG', '/D_CRT_SECURE_NO_WARNINGS')
}

# The library sources need the private headers under src/, and the algorithm
# tests include them directly (test_aes_soft.c includes "aead_internal.h"), so
# these directories are on the include path for the whole build.  CMake does the
# same per test target.
$defines = @(
    '/DAEAD_ARCH_X86_64=1',
    '/DAEAD_TESTING=1',
    ('/I' + (Quote (Join-Path $Root 'include'))),
    ('/I' + (Quote (Join-Path $Root 'tests\harness'))),
    ('/I' + (Quote (Join-Path $Root 'src\core'))),
    ('/I' + (Quote (Join-Path $Root 'src\soft'))),
    ('/I' + (Quote (Join-Path $Root 'src\modes'))),
    ('/I' + (Quote (Join-Path $Root 'src\aead'))),
    ('/I' + (Quote (Join-Path $Root 'src\api'))),
    ('/I' + (Quote (Join-Path $Root 'src\x86'))),
    ('/I' + (Quote (Join-Path $Root 'tests')))
)

# ---------------------------------------------------------------------------
# Generate the cmd script
# ---------------------------------------------------------------------------
$lines = New-Object System.Collections.Generic.List[string]
$lines.Add('@echo off')
$lines.Add('call "' + $vcvars + '" >nul 2>&1')
$lines.Add('if errorlevel 1 exit /b 90')
$lines.Add('cl 2>&1 | findstr /C:"Version"')

$compileSteps = New-Object System.Collections.Generic.List[string]
$libObjects = @()
$harnessObjects = @()

function Add-Compile([string]$src, [string[]]$extra, [bool]$isCxx = $false) {
    $objName = [System.IO.Path]::GetFileNameWithoutExtension($src) + '.obj'
    $obj = Join-Path $ObjDir $objName
    $flags = $script:cFlags
    if ($isCxx) {
        # /permissive- is valid (and wanted) for C++ only.
        $flags = @($script:cFlags + '/permissive-')
    }
    $all = @('/c', ('/Fo:' + (Quote $obj))) + $flags + $script:optFlags + $script:defines + $extra + @($src)
    $quoted = ($all | ForEach-Object { Quote $_ }) -join ' '
    $script:lines.Add('cl ' + $quoted)
    $script:lines.Add('if errorlevel 1 exit /b 1')
    return $obj
}

foreach ($src in $libSources) {
    $libObjects += Add-Compile $src (Get-ArchFlags $src)
}
foreach ($src in $harnessSources) {
    $harnessObjects += Add-Compile $src @()
}

$libPath = Join-Path $OutDir 'aead.lib'
$quotedLibObjects = ($libObjects | ForEach-Object { Quote $_ }) -join ' '
$quotedHarnessObjects = ($harnessObjects | ForEach-Object { Quote $_ }) -join ' '
$lines.Add('lib /nologo /OUT:' + (Quote $libPath) + ' ' + $quotedLibObjects)
$lines.Add('if errorlevel 1 exit /b 2')

foreach ($t in $testSources) {
    $isCxx = $false
    if ($t.PSObject.Properties.Name -contains 'Cxx') { $isCxx = [bool]$t.Cxx }
    $tObj = Add-Compile $t.Src @() $isCxx
    $exe = Join-Path $OutDir ($t.Name + '.exe')
    $lines.Add('cl /nologo /Fe:' + (Quote $exe) + ' ' + (Quote $tObj) + ' ' +
               $quotedHarnessObjects + ' ' + (Quote $libPath))
    $lines.Add('if errorlevel 1 exit /b 3')
}

$lines.Add('exit /b 0')
Set-Content -LiteralPath $BuildCmd -Value $lines -Encoding ASCII

Write-Step "sources: lib=$($libSources.Count) harness=$($harnessObjects.Count) tests=$($testSources.Count)"
Write-Step 'compiling with cl.exe (/W4 /WX)'

$output = & cmd.exe /c ('"' + $BuildCmd + '" 2>&1')
$code = $LASTEXITCODE
$output | Set-Content -LiteralPath $LogFile -Encoding UTF8

$diag = @($output | Where-Object { $_ -match 'warning [A-Z]+[0-9]+|error [A-Z]+[0-9]+|error:' })
if ($diag.Count -gt 0) {
    $diag | ForEach-Object { Write-Host $_ }
}

if ($code -ne 0) {
    $output | Select-Object -Last 25 | ForEach-Object { Write-Host $_ }
    Fail "build failed with exit code $code (see $LogFile)"
}

$warningCount = @($output | Where-Object { $_ -match 'warning [A-Z]+[0-9]+' }).Count
Write-Step "warnings: $warningCount"

# ---------------------------------------------------------------------------
# Results
# ---------------------------------------------------------------------------
$lib = Get-Item -LiteralPath $libPath
Write-Step ("aead.lib: {0} bytes" -f $lib.Length)

foreach ($t in $testSources) {
    $exe = Join-Path $OutDir ($t.Name + '.exe')
    if (-not (Test-Path -LiteralPath $exe)) {
        Fail "expected executable missing: $exe"
    }
    $item = Get-Item -LiteralPath $exe
    Write-Step ("{0}: {1} bytes" -f $item.Name, $item.Length)
}

if ($RunTests) {
    Write-Step 'running tests'
    $failed = 0
    foreach ($t in $testSources) {
        $exe = Join-Path $OutDir ($t.Name + '.exe')
        Write-Host "--- $($t.Name)"
        & $exe
        if ($LASTEXITCODE -ne 0) { $failed++ }
    }
    if ($failed -ne 0) { Fail "$failed test executable(s) failed" }
    Write-Step 'all tests passed'
}

Write-Step "log: $LogFile"
Write-Host 'RESULT: PASS'

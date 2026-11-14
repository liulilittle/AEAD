#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp241-msvc.log
: > "$LOG"

echo "=== doc's vcvars path exists? ===" >> "$LOG"
V="C:/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC/Auxiliary/Build/vcvars64.bat"
if [ -f "$V" ]; then echo "  EXISTS: $V" >> "$LOG"; else echo "  MISSING: $V" >> "$LOG"; fi

echo "=== cl.exe on PATH: version and location ===" >> "$LOG"
command -v cl.exe >> "$LOG" 2>&1 || echo "  cl.exe not on PATH" >> "$LOG"
cl.exe 2>&1 | head -1 >> "$LOG"

echo "=== other MSVC installs (vswhere) ===" >> "$LOG"
VSW="/mnt/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe"
if [ -f "$VSW" ]; then
  "$VSW" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 \
    -property installationPath >> "$LOG" 2>&1
  "$VSW" -latest -property catalog_productDisplayVersion >> "$LOG" 2>&1
else
  echo "  vswhere not found at $VSW" >> "$LOG"
fi

echo "=== build-msvc.ps1: what does it actually use? ===" >> "$LOG"
grep -n 'vcvars\|cl.exe\|VC\\\\\|VsDevCmd\|19\.' scripts/build-msvc.ps1 2>/dev/null | head -10 >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"


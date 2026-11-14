#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp241-msvcwhich.log
: > "$LOG"

echo "=== cl.exe on PATH resolves to ===" >> "$LOG"
command -v cl.exe >> "$LOG" 2>&1

echo >> "$LOG"
echo "=== version of the cl.exe in the 18\\BuildTools tree ===" >> "$LOG"
CL18="/mnt/c/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC/Tools/MSVC"
if [ -d "$CL18" ]; then
  ls "$CL18" >> "$LOG"
  BIN=$(find "$CL18" -name cl.exe -path '*Hostx64/x64*' 2>/dev/null | head -1)
  echo "  binary: $BIN" >> "$LOG"
  if [ -n "$BIN" ]; then
    "$BIN" 2>&1 | head -1 | iconv -f CP936 -t UTF-8 2>/dev/null | head -1 >> "$LOG"
  fi
else
  echo "  no 18\\BuildTools MSVC tools dir" >> "$LOG"
fi

echo >> "$LOG"
echo "=== version of the cl.exe in the 2022\\Enterprise tree ===" >> "$LOG"
CL22="/mnt/c/Program Files/Microsoft Visual Studio/2022/Enterprise/VC/Tools/MSVC"
if [ -d "$CL22" ]; then
  ls "$CL22" >> "$LOG"
  BIN22=$(find "$CL22" -name cl.exe -path '*Hostx64/x64*' 2>/dev/null | head -1)
  echo "  binary: $BIN22" >> "$LOG"
  if [ -n "$BIN22" ]; then
    "$BIN22" 2>&1 | head -1 | iconv -f CP936 -t UTF-8 2>/dev/null | head -1 >> "$LOG"
  fi
fi

echo >> "$LOG"
echo "=== vswhere latest install path ===" >> "$LOG"
VSW="/mnt/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe"
[ -f "$VSW" ] && "$VSW" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath >> "$LOG" 2>&1
echo "=== DONE ===" >> "$LOG"
cat "$LOG"


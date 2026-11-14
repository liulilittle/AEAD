#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp241-msvcpath.log
: > "$LOG"

echo "=== all candidate vcvars64.bat on this machine ===" >> "$LOG"
for base in \
  "/mnt/c/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC/Auxiliary/Build/vcvars64.bat" \
  "/mnt/c/Program Files/Microsoft Visual Studio/2022/Enterprise/VC/Auxiliary/Build/vcvars64.bat" \
  "/mnt/c/Program Files/Microsoft Visual Studio/2022/Professional/VC/Auxiliary/Build/vcvars64.bat" \
  "/mnt/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" \
  "/mnt/c/Program Files/Microsoft Visual Studio/2022/BuildTools/VC/Auxiliary/Build/vcvars64.bat" ; do
  if [ -f "$base" ]; then echo "  EXISTS: $base" >> "$LOG"; else echo "  missing: $base" >> "$LOG"; fi
done

echo >> "$LOG"
echo "=== what does build-msvc.ps1 actually resolve? ===" >> "$LOG"
# Run the script's own locator logic (read-only): it prints the path it picks.
sed -n '71,100p' scripts/build-msvc.ps1 >> "$LOG"

echo >> "$LOG"
echo "=== cl.exe version, ASCII-safe ===" >> "$LOG"
cl.exe 2>&1 | head -1 | iconv -f CP936 -t UTF-8 2>/dev/null | head -1 >> "$LOG" || \
  cl.exe 2>&1 | head -1 | tr -cd '0-9.' >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"


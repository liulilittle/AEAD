#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp241-final.log
: > "$LOG"

echo "=== doc environment claims vs live ===" >> "$LOG"
printf '  %-14s %s\n' "uname" "$(uname -srm)" >> "$LOG"
printf '  %-14s %s\n' "gcc" "$(gcc --version | head -1)" >> "$LOG"
printf '  %-14s %s\n' "cmake" "$(cmake --version | head -1)" >> "$LOG"
printf '  %-14s %s\n' "cl.exe" "$(cl.exe 2>&1 | head -1 | tr -d '\r' | sed 's/.*Version //; s/ for.*//')" >> "$LOG"
echo "  doc MSVC path exists: $([ -f 'C:/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC/Auxiliary/Build/vcvars64.bat' ] && echo yes || echo no)" >> "$LOG"
echo "  real MSVC path exists: $([ -f 'C:/Program Files/Microsoft Visual Studio/2022/Enterprise/VC/Auxiliary/Build/vcvars64.bat' ] && echo yes || echo no)" >> "$LOG"

echo >> "$LOG"
echo "=== doc sections updated ===" >> "$LOG"
grep -c '0.05-0.10x' docs/performance.md | sed 's/^/  new-table marker hits: /' >> "$LOG"
grep -c 'Superseded 2026-10-22' docs/performance.md | sed 's/^/  superseded marker hits: /' >> "$LOG"
grep -c '19.51' docs/build/VERIFICATION_BUILD.md | sed 's/^/  stale MSVC version hits: /' >> "$LOG"
grep -c '18\\BuildTools' docs/build/VERIFICATION_BUILD.md | sed 's/^/  stale vcvars path hits: /' >> "$LOG"

echo >> "$LOG"
echo "=== reproduce command (default + both backends) ===" >> "$LOG"
grep -n 'b-full' .opencode/tmp/bench_ratio.sh >> "$LOG" 2>&1 || echo "  no b-full reference (good)" >> "$LOG"

echo >> "$LOG"
echo "=== tree coverage gate still green ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp241-gate.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -2 build/sp241-gate.log >> "$LOG"

echo >> "$LOG"
echo "=== changed scripts parse ===" >> "$LOG"
for f in .opencode/tmp/bench_ratio.sh scripts/check-tree-coverage.sh; do
  bash -n "$f" && echo "  OK $f" >> "$LOG" || echo "  FAIL $f" >> "$LOG"
done
echo "=== DONE ===" >> "$LOG"
cat "$LOG"


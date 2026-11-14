#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp241-final2.log
: > "$LOG"

echo "=== VERIFICATION_BUILD.md is back to its original claims ===" >> "$LOG"
grep -n '19.51.36257\|18\\BuildTools' docs/build/VERIFICATION_BUILD.md | head -4 >> "$LOG"
echo "  residual 19.44 / 2022-Enterprise hits: $(grep -c '19\.44\|2022\\Enterprise' docs/build/VERIFICATION_BUILD.md)" >> "$LOG"

echo >> "$LOG"
echo "=== performance.md section 9 rewritten ===" >> "$LOG"
grep -c '0.05-0.10x' docs/performance.md | sed 's/^/  new-table hits: /' >> "$LOG"
grep -c 'Superseded 2026-10-22' docs/performance.md | sed 's/^/  superseded hits: /' >> "$LOG"

echo >> "$LOG"
echo "=== MSVC toolchain selection: what the script actually uses ===" >> "$LOG"
VSW="/mnt/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe"
"$VSW" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath >> "$LOG" 2>&1
CL18="/mnt/c/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/VC/Tools/MSVC/14.51.36231/bin/Hostx64/x64/cl.exe"
[ -f "$CL18" ] && "$CL18" 2>&1 | sed -n '2p' | iconv -f CP936 -t UTF-8 2>/dev/null >> "$LOG"

echo >> "$LOG"
echo "=== tree coverage gate ===" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh > build/sp241-gate2.log 2>&1
echo "  rc=$?" >> "$LOG"
tail -1 build/sp241-gate2.log >> "$LOG"

echo >> "$LOG"
echo "=== changed files parse / run ===" >> "$LOG"
bash -n .opencode/tmp/bench_ratio.sh && echo "  bash -n OK bench_ratio.sh" >> "$LOG"
grep -c 'rm -f "$OUT/p"' .opencode/tmp/bench_ratio.sh | sed 's/^/  stale-cleanup hits: /' >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"


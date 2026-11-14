#!/usr/bin/env bash
# Read-only: survey /home/jay for a COMPLETE AEAD restoration source.
# NO restore, NO delete.
set +e

echo "===== all /home/jay top dirs that look AEAD-related (file counts) ====="
for d in /home/jay/*/; do
  base=$(basename "$d")
  case "$base" in
    *aead*|native-ctrl|sp6b|audit-*|wt-*) ;;
    *) continue ;;
  esac
  n=$(find "$d" -type f 2>/dev/null | wc -l)
  sve=$([ -e "$d/src/arm/sve2_kernels.c" ] && echo YES || echo no)
  cmk=$([ -e "$d/CMakeLists.txt" ] && echo yes || echo no)
  mc=$(ls "$d/.opencode/memory.md" 2>/dev/null && echo mem || echo -)
  git=$([ -d "$d/.git" ] && echo GIT || echo -)
  newest=$(find "$d" -type f -newermt "2026-11-08" 2>/dev/null | wc -l)
  echo "$base  files=$n sve2=$sve cmake=$cmk $mc $git recent_files(>11-08)=$newest"
done

echo; echo "===== broader: any dir on /home/jay with src/arm/sve2_kernels.c ====="
find /home/jay -maxdepth 7 -path '*/src/arm/sve2_kernels.c' 2>/dev/null

echo; echo "===== any .git under /home/jay that mentions aead (bounded) ====="
find /home/jay -maxdepth 3 -name HEAD -path '*.git/*' 2>/dev/null | while read h; do
  repo=$(dirname "$(dirname "$h")")
  grep -qiE 'aead' "$repo/.git/config" 2>/dev/null && echo "REF: $repo"
done

echo; echo "===== newest AEAD source files on /home/jay (top 15 by mtime) ====="
find /home/jay -maxdepth 6 -type f \( -name 'sve2_kernels.c' -o -name 'aead_core.c' -o -name 'pq_keccak.c' \) -printf '%TY-%m-%d_%TH:%TM  %p\n' 2>/dev/null | sort -r | head -15

echo "== done =="


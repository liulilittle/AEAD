#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp239-probes.log
: > "$LOG"
mkdir -p .opencode/tmp
for p in scripts/probes/*.c; do
  b=$(basename "$p" .c)
  out=".opencode/tmp/sp239-$b"
  echo "=== $b" >> "$LOG"
  case "$b" in
    *gfni*|*ctr-floor*|*cbc-chain*)
      cc="gcc -O2 -mavx512f -mgfni -mavx512vl"
      ;;
    *)
      cc="gcc -O2"
      ;;
  esac
  # shellcheck disable=SC2086
  if $cc -Iinclude -Iscripts/probes -o "$out" "$p" > "build/sp239-cc-$b.log" 2>&1; then
    echo "  compile OK" >> "$LOG"
    timeout 300 "$out" > "build/sp239-run-$b.log" 2>&1
    echo "  run EXIT=$?" >> "$LOG"
    tail -4 "build/sp239-run-$b.log" >> "$LOG"
  else
    echo "  COMPILE FAILED" >> "$LOG"
    head -4 "build/sp239-cc-$b.log" >> "$LOG"
  fi
done
echo "=== DONE" >> "$LOG"


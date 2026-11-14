#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp239-probes2.log
: > "$LOG"
LIB=build/wsl-release-native/libaead.a
[ -f "$LIB" ] || LIB=build-deliver/libaead.a
echo "lib=$LIB" >> "$LOG"

for p in scripts/probes/*.c; do
  b=$(basename "$p" .c)
  out=".opencode/tmp/sp239-$b"
  echo "=== $b" >> "$LOG"
  case "$b" in
    *ctr-floor*|*cbc-chain*)
      flags="-O2 -mavx512f -mgfni -mavx512vl"
      ;;
    *round-cost*)
      flags="-O2 -mgfni -mavx2"
      ;;
    *block-entries*)
      flags="-O2 -mgfni -mavx2"
      ;;
    sha3-permutation-probe)
      flags="-O2 -mbmi -mavx512f -mavx512vl"
      ;;
    *)
      flags="-O2"
      ;;
  esac
  # shellcheck disable=SC2086
  if gcc $flags -Iinclude -Iscripts/probes -o "$out" "$p" "$LIB" \
      > "build/sp239-cc2-$b.log" 2>&1; then
    echo "  compile OK" >> "$LOG"
    timeout 300 "$out" > "build/sp239-run2-$b.log" 2>&1
    echo "  run EXIT=$?" >> "$LOG"
    tail -5 "build/sp239-run2-$b.log" >> "$LOG"
  else
    echo "  COMPILE FAILED" >> "$LOG"
    head -6 "build/sp239-cc2-$b.log" >> "$LOG"
  fi
done
echo "=== DONE" >> "$LOG"


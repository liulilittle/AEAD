#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
OUT=.opencode/tmp/sp241-fair
LOG=build/sp241-size.log
: > "$LOG"

# Same probe, both sizes.  The doc-era harness used BUF_BYTES and ran REPEATS
# calls inside one timed region; a single 64 KiB call may hit a different
# OpenSSL path than 9 x 8 KiB calls.  Measure both.
sed -e 's/#define SZ (64u\*1024u)/#define SZ (8u*1024u)/' \
    -e 's/64 KiB, median of 9/8 KiB, median of 9/' \
    "$OUT/fair.c" > "$OUT/fair8k.c"

gcc -std=c99 -O3 -Iinclude "$OUT/fair8k.c" build/wsl-release-native/libaead.a -lcrypto \
    -o "$OUT/fair8k" > "$OUT/cc8.log" 2>&1
echo "cc rc=$?" >> "$LOG"
head -3 "$OUT/cc8.log" >> "$LOG"
if [ -x "$OUT/fair8k" ]; then
  echo "=== 8 KiB (doc's size) ===" >> "$LOG"
  timeout 300 "$OUT/fair8k" >> "$LOG" 2>&1
fi
echo "=== 64 KiB ===" >> "$LOG"
timeout 300 "$OUT/fair" >> "$LOG" 2>&1
echo "=== DONE ===" >> "$LOG"
cat "$LOG"


#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp242-kernels.log
: > "$LOG"

# Which digest kernel does auto select on this host?  The dispatch test prints it.
BIN=./build/wsl-release-native/tests/digest/test_digest_dispatch
if [ ! -x "$BIN" ]; then
  echo "  MISSING: $BIN" >> "$LOG"
  cat "$LOG"; exit 1
fi

echo "=== auto selection per algorithm ===" >> "$LOG"
AEAD_TEST_VERBOSE=1 timeout 200 "$BIN" > build/sp242-dispatch.log 2>&1
echo "  rc=$?" >> "$LOG"
grep -E '\->|select|MD5|SHA-256|SHA-512|BLAKE|SHA3|SHAKE' build/sp242-dispatch.log | head -25 >> "$LOG"

echo >> "$LOG"
echo "=== raw dispatch lines ===" >> "$LOG"
grep -E '^[A-Za-z0-9-]+ -> ' build/sp242-dispatch.log | head -20 >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"


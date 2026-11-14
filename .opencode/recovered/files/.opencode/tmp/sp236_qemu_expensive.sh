#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
TREE=build/wsl-release-native
LOG=build/sp236-qemu-expensive.log
: > "$LOG"
for name in aead_openssl_diff api_x509_ed25519_openssl_diff api_x509_openssl_diff \
            digest_openssl digest_sm3_batch_openssl digest_sm3_openssl \
            pubkey_ed25519_openssl_diff; do
  BIN=$(find "$TREE" -name "test_${name}" -type f 2>/dev/null | head -1)
  if [ -z "$BIN" ]; then
    # binary names differ from test names; find via CTestTestfile
    BIN=$(grep -rh "add_test(${name} " "$TREE"/tests/*/CTestTestfile.cmake 2>/dev/null \
          | head -1 | sed -E 's/.*add_test\([a-z0-9_]+ +"([^"]+)".*/\1/')
  fi
  if [ -z "$BIN" ] || [ ! -x "$BIN" ]; then
    echo "$name BINARY-NOT-FOUND" >> "$LOG"
    continue
  fi
  start=$(date +%s)
  AEAD_FORCE_BACKEND=soft timeout 900 qemu-x86_64 -cpu qemu64 "$BIN" > /dev/null 2>&1
  rc=$?
  end=$(date +%s)
  echo "$name rc=$rc elapsed=$((end-start))s $(basename "$BIN")" >> "$LOG"
done
cat "$LOG"


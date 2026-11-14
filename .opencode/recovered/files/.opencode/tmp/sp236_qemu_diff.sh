#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
BIN=build/wsl-release-native/tests/aead/test_aead_openssl_diff
if [ ! -x "$BIN" ]; then
  echo "binary missing: $BIN"
  find build/wsl-release-native -name 'test_aead_openssl_diff' -type f 2>/dev/null | head -3
  exit 1
fi
echo "=== qemu-x86_64 -cpu qemu64 (soft backend via env) ==="
start=$(date +%s)
AEAD_AEAD_BACKEND=soft timeout 900 qemu-x86_64 -cpu qemu64 "$BIN" > /mnt/f/AEAD/build/sp236-qemu-diff.log 2>&1
rc=$?
end=$(date +%s)
echo "rc=$rc elapsed=$((end-start))s"
tail -3 /mnt/f/AEAD/build/sp236-qemu-diff.log


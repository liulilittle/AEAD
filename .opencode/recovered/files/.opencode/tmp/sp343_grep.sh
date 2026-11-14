#!/usr/bin/env bash
# SP343: grep for $( ... | ... ) patterns in scripts.
cd /mnt/f/AEAD || exit 1
grep -rn '\$(' scripts/*.sh scripts/floor-model/*.sh scripts/ed25519/*.sh 2>/dev/null | grep '|' | head -20
echo "=== also check tests/ ==="
grep -rn '\$(' tests/**/*.sh 2>/dev/null | grep '|' | head -10


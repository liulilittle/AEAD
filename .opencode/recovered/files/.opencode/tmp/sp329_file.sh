#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
D=build/async-usability/examples/async
echo "=== async_file_encrypt ==="
timeout 10 "$D/async_file_encrypt" 2>&1 | head -20
echo "file_encrypt rc=$?"


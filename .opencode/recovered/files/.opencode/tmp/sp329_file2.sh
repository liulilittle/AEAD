#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
D=build/async-usability/examples/async
T=/mnt/f/AEAD/.opencode/tmp
KEY=$T/sp329_key.bin
IN=$T/sp329_in.bin
OUT=$T/sp329_out.bin
DEC=$T/sp329_dec.bin
dd if=/dev/urandom of=$KEY bs=32 count=1 status=none
dd if=/dev/urandom of=$IN bs=1024 count=8 status=none
echo "=== seal ==="
timeout 10 "$D/async_file_encrypt" seal $IN $OUT $KEY 2>&1 | head -10
echo "seal rc=$?"
echo "=== open ==="
timeout 10 "$D/async_file_encrypt" open $OUT $DEC $KEY 2>&1 | head -10
echo "open rc=$?"
echo "=== verify roundtrip ==="
cmp $IN $DEC && echo "ROUNDTRIP OK" || echo "ROUNDTRIP FAIL"


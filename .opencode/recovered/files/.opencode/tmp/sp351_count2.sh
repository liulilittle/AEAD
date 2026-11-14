#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
OBJ=build/wsl-release-native/CMakeFiles/aead.dir/src/core/aead_core.c.o
objdump -d "$OBJ" > /tmp/sp351_dis.txt 2>&1
# find the line number of <aead_secure_zero>:
start=$(grep -n '<aead_secure_zero>:' /tmp/sp351_dis.txt | head -1 | cut -d: -f1)
echo "start line: $start"
# print the next 200 lines
sed -n "${start},$((start+200))p" /tmp/sp351_dis.txt > /tmp/sp351_fn.txt
echo "=== function body lines: $(wc -l < /tmp/sp351_fn.txt) ==="
echo "movb \$0x0 count: $(grep -c 'movb.*\$0x0' /tmp/sp351_fn.txt)"
echo "movaps count: $(grep -c 'movaps' /tmp/sp351_fn.txt)"
echo "pxor count: $(grep -c 'pxor' /tmp/sp351_fn.txt)"
echo "=== byte offsets written (tail path) ==="
grep -oE 'movb\s+\$0x0,0x[0-9a-f]+\(' /tmp/sp351_fn.txt | grep -oE '0x[0-9a-f]+' | tr -d '()' | sort -u | head -20


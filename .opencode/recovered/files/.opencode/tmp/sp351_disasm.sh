#!/usr/bin/env bash
# SP351: disassemble aead_secure_zero to verify the volatile writes survive -O3.
cd /mnt/f/AEAD || exit 1
OBJ=build/wsl-release-native/CMakeFiles/aead.dir/src/core/aead_core.c.o
if [ ! -f "$OBJ" ]; then
    echo "object not found: $OBJ"
    # find it
    find build/wsl-release-native -name 'aead_core.c.o' 2>/dev/null | head -3
    exit 1
fi
echo "=== object: $OBJ ==="
objdump -d "$OBJ" | grep -A 60 '<aead_secure_zero>:' | head -70


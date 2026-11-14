#!/bin/bash
cd /mnt/f/AEAD/build-deliver-aarch64
echo "=== default cpu chacha20 verbose ==="
ctest -R '^arm_sve2_chacha20$' -V 2>&1 | grep -iE "sve2|hwcaps|group|skipped|passed|failed" | head -20
echo "=== auxv probe: default guest HWCAP2 ==="
cat > /mnt/f/AEAD/.opencode/tmp/sp241_auxv.c <<'EOF'
#include <stdio.h>
int main(void){return 0;}
EOF
# use the chacha binary's own print: run with a marker env
QEMU_CPU=max ./tests/arm/test_arm_sve2_chacha20 2>&1 | grep -iE "raw HWCAP2|block group|sve2_available|skipped" | head -6
echo "RC=$?"


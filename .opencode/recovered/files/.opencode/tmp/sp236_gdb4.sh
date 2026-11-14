#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
BIN=./build/wsl-release-native/tests/pq/test_pq_simd
cat > .opencode/tmp/sp236.gdb4 <<'EOF'
set pie off
continue
info registers rip
x/2i $rip
bt 5
info symbol $rip
quit
EOF
timeout 300 qemu-x86_64 -cpu Haswell -g 1237 "$BIN" > build/sp236-hw-gdb3.log 2>&1 &
sleep 2
timeout 90 gdb -q -batch -ex 'set debuginfod enabled off' \
    -ex 'set breakpoint on-fork off' \
    -ex 'target remote :1237' -x .opencode/tmp/sp236.gdb4 "$BIN" 2>&1 | tail -14
wait 2>/dev/null


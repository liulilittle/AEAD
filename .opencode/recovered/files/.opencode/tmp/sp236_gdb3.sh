#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
BIN=./build/wsl-release-native/tests/pq/test_pq_simd
cat > .opencode/tmp/sp236.gdb3 <<'EOF'
continue
info registers rip
x/2i $rip
bt 6
quit
EOF
timeout 300 qemu-x86_64 -cpu Haswell -g 1236 "$BIN" > build/sp236-hw-gdb2.log 2>&1 &
sleep 2
timeout 90 gdb -q -batch -ex 'set debuginfod enabled off' \
    -ex 'target remote :1236' -x .opencode/tmp/sp236.gdb3 "$BIN" 2>&1 | tail -18
wait 2>/dev/null


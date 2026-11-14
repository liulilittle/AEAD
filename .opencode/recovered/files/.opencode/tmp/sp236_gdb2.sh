#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
BIN=./build/wsl-release-native/tests/pq/test_pq_simd
cat > .opencode/tmp/sp236.gdb2 <<'EOF'
run
info registers rip
x/2i $rip
bt 6
quit
EOF
timeout 300 qemu-x86_64 -cpu Haswell -g 1235 "$BIN" > build/sp236-hw-gdb.log 2>&1 &
sleep 2
timeout 90 gdb -q -batch -ex 'target remote :1235' -x .opencode/tmp/sp236.gdb2 "$BIN" 2>&1 | tail -20
wait 2>/dev/null


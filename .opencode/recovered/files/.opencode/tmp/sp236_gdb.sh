#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
BIN=./build/wsl-release-native/tests/pq/test_pq_simd
cat > .opencode/tmp/sp236.gdb <<'EOF'
run
bt 8
info registers rip
x/2i $rip
quit
EOF
timeout 300 qemu-x86_64 -cpu Haswell -g 1234 "$BIN" > build/sp236-haswell-run.log 2>&1 &
QPID=$!
sleep 2
timeout 60 gdb -q -batch -x .opencode/tmp/sp236.gdb "$BIN" 2>&1 | tail -25
wait $QPID 2>/dev/null
echo "=== qemu run tail:"
tail -3 build/sp236-haswell-run.log


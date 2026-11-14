#!/usr/bin/env bash
# SP236: prove the AVX2/AVX-512VL gates in test_pq_simd.c have teeth.
# Mutation A: remove the AVX2 gate  -> qemu64 (no AVX) must trap again.
# Mutation B: remove the VL gate    -> qemu Haswell must trap again.
set -u
cd /mnt/f/AEAD || exit 1
BK=.opencode/backups
TS=$(date +%Y%m%d-%H%M%S)
LOG=build/sp236-pqsimd-mut.log
: > "$LOG"
cp tests/pq/test_pq_simd.c "$BK/test_pq_simd.c.$TS.sp236"

run_case() {
    local label="$1" cpu="$2"
    cmake --build build/wsl-release-native --target test_pq_simd > /dev/null 2>&1
    timeout 300 qemu-x86_64 -cpu "$cpu" ./build/wsl-release-native/tests/pq/test_pq_simd \
        > "build/sp236-mut-$label.log" 2>&1
    echo "  $label ($cpu) EXIT=$? (want non-zero)"
}

echo "=== MUTATION A: remove the AVX2 gate" >> "$LOG"
python3 - <<'PY' >> "$LOG" 2>&1
import io
p='tests/pq/test_pq_simd.c'
s=io.open(p,encoding='utf-8',newline='').read()
old='    if (aead_cpu_has(AEAD_CPU_AVX2) == 0) {\n        (void)printf("  skip: no AVX2 x4 keccak tier on this CPU/build\\n");\n        return;\n    }\n'
assert s.count(old)==1, s.count(old)
io.open(p,'w',encoding='utf-8',newline='').write(s.replace(old,''))
print('AVX2 gate removed')
PY
run_case A qemu64 >> "$LOG"
cp "$BK/test_pq_simd.c.$TS.sp236" tests/pq/test_pq_simd.c

echo "=== MUTATION B: remove the AVX-512VL gate" >> "$LOG"
python3 - <<'PY' >> "$LOG" 2>&1
import io
p='tests/pq/test_pq_simd.c'
s=io.open(p,encoding='utf-8',newline='').read()
old='        if (aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL) != 0) {\n'
assert s.count(old)==1, s.count(old)
io.open(p,'w',encoding='utf-8',newline='').write(s.replace(old,'        if (1) {\n'))
print('VL gate removed')
PY
run_case B Haswell >> "$LOG"
cp "$BK/test_pq_simd.c.$TS.sp236" tests/pq/test_pq_simd.c

echo "=== RESTORED: native + qemu64 + Haswell must all be 0" >> "$LOG"
cmake --build build/wsl-release-native --target test_pq_simd > /dev/null 2>&1
for cpu in native qemu64 Haswell max; do
    if [ "$cpu" = native ]; then BIN=./build/wsl-release-native/tests/pq/test_pq_simd
    else BIN="qemu-x86_64 -cpu $cpu ./build/wsl-release-native/tests/pq/test_pq_simd"; fi
    timeout 300 $BIN > /dev/null 2>&1
    echo "  $cpu EXIT=$? (want 0)" >> "$LOG"
done
echo "=== DONE" >> "$LOG"


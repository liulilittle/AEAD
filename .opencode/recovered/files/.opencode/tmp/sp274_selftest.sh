#!/usr/bin/env bash
# SP274: selftest for check-doc-commands.py --target coverage.
#
# Asserts:
#   1. real tree PASS;
#   2. tree absent -> FAIL (not a silent skip);
#   3. tree present but target missing -> FAIL naming the target;
#   4. tree present and target present -> PASS for that target.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp274-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/docs"

cat > "$FIX/README.md" <<'EOF'
cmake --build build/wsl-release-native --target bench_digest
EOF
cat > "$FIX/docs/performance.md" <<'EOF'
cmake --build build/wsl-release-native --target bench_nonexistent
EOF

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-commands.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'RESULT: PASS'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 2. tree absent -> FAIL ==="
mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-commands.py")
printf '%s\n' "$mut" > "$FIX/gate.py"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'not checked: build tree'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. tree present, target missing -> FAIL ==="
mkdir -p "$FIX/build/wsl-release-native"
printf 'build bench_digest: phony\n' > "$FIX/build/wsl-release-native/build.ninja"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'bench_nonexistent not in the configured tree'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. tree present, target present -> PASS for that target ==="
printf 'build bench_digest: phony\nbuild bench_nonexistent: phony\n' \
    > "$FIX/build/wsl-release-native/build.ninja"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ]; then
    echo "  ok: rc=0"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
if [ "$rc" -eq 0 ]; then
    echo "SELFTEST: PASS"
else
    echo "SELFTEST: FAIL"
fi
exit "$rc"


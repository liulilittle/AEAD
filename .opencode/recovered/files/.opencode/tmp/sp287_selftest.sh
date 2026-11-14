#!/usr/bin/env bash
# SP287: selftest for check-doc-enum-comments.py multi-member support.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp287-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-enum-comments.py" 2>&1)
r=$?
echo "$out" | head -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'members: 314'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-enum-comments.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. two members on one line, no comment -> counted ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef enum aead_test_alg {
    AEAD_TEST_A, AEAD_TEST_B,
    AEAD_TEST_C
} aead_test_alg;
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | head -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'members: 3'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. two members on one line with trailing comment -> counted, no drift ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef enum aead_test_alg {
    AEAD_TEST_A, AEAD_TEST_B, /* the pair */
    AEAD_TEST_C
} aead_test_alg;
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | head -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'members: 3'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. detached comment naming a member -> FAIL ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef enum aead_test_alg {
    /* AEAD_TEST_A is first */
    AEAD_TEST_A,
    AEAD_TEST_B
} aead_test_alg;
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'detached'; then
    echo "  ok: rc=$r"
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


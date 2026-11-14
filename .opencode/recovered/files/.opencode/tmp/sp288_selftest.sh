#!/usr/bin/env bash
# SP288: selftest for check-doc-field-comments.py AEAD_ALIGN line-number fix.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp288-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-field-comments.py" 2>&1)
r=$?
echo "$out" | head -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'fields: 227'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-field-comments.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. AEAD_ALIGN field with trailing comment -> no detached ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef struct aead_test_ctx {
    AEAD_ALIGN(16)
        uint8_t opaque[32]; /* the context */
} aead_test_ctx;
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | head -2
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'detached comment lines (FAIL if any): 0'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. AEAD_ALIGN field WITHOUT comment -> no detached ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef struct aead_test_ctx {
    AEAD_ALIGN(16)
        uint8_t opaque[32];
} aead_test_ctx;
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | head -2
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'detached comment lines (FAIL if any): 0'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. detached comment inside struct -> FAIL ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef struct aead_test_ctx {
    /* a detached comment */
    uint8_t opaque[32];
} aead_test_ctx;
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


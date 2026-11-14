#!/usr/bin/env bash
# SP282: selftest for check-doc-field-comments.py AEAD_ALIGN field recognition.
#
# Asserts:
#   1. real tree PASS;
#   2. AEAD_ALIGN field with a trailing comment -> recognised (not detached);
#   3. AEAD_ALIGN field WITHOUT a comment -> reported as a gap;
#   4. detached comment after an AEAD_ALIGN field -> FAIL.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp282-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/docs/api"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-field-comments.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'RESULT: PASS'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-field-comments.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. AEAD_ALIGN field with trailing comment -> recognised ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef struct {
    AEAD_ALIGN(64) uint8_t opaque[832]; /* key bytes */
} aead_x;
EOF
printf 'The aead_x struct is documented.\n' > "$FIX/docs/api/x.md"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'detached comment lines (FAIL if any): 0'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. AEAD_ALIGN field WITHOUT comment -> gap reported ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef struct {
    AEAD_ALIGN(64) uint8_t opaque[832];
} aead_x;
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'aead_x.*1/1 commented; missing: opaque'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. detached comment after AEAD_ALIGN field -> FAIL ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef struct {
    AEAD_ALIGN(64) uint8_t opaque[832];
    /* detached */
} aead_x;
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


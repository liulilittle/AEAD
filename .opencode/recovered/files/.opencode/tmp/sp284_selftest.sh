#!/usr/bin/env bash
# SP284: selftest for check-doc-api-comments.py multi-line support.
#
# Asserts:
#   1. real tree PASS;
#   2. multi-line declaration under a comment -> covered (PASS);
#   3. multi-line declaration with NO comment -> FAIL;
#   4. multi-line declaration family (3 consecutive) under one comment -> PASS;
#   5. detached comment above a multi-line declaration -> FAIL.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp284-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/docs/api"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-api-comments.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'RESULT: PASS'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-api-comments.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. multi-line declaration under a comment -> PASS ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
/*
 * Documents aead_foo.
 */
AEAD_API int aead_foo(int a,
                      int b);
EOF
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
echo "=== 3. multi-line declaration with NO comment -> FAIL ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
#define AEAD_X 1
AEAD_API int aead_foo(int a,
                      int b);
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'undocumented'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. family of 3 multi-line declarations under one comment -> PASS ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
/*
 * Documents the aead_* family.
 */
AEAD_API int aead_foo(int a,
                      int b);
AEAD_API int aead_bar(int c,
                      int d);
AEAD_API int aead_baz(int e,
                      int f);
EOF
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
echo "=== 5. detached comment above a multi-line declaration -> FAIL ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
/* Documents aead_foo. */

AEAD_API int aead_foo(int a,
                      int b);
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


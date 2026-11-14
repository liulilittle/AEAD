#!/usr/bin/env bash
# SP297: selftest for check-doc-macro-usage.py include/aead scan fix.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp297-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/src" "$FIX/examples" "$FIX/docs" "$FIX/scripts"
cp "$ROOT"/include/aead/*.h "$FIX/include/aead/"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-macro-usage.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q '10 unused macro'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-macro-usage.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. macro used only in ANOTHER public header -> NOT unused ==="
cat > "$FIX/include/aead/zz.h" <<'EOF'
#define AEAD_TEST_CROSS_HDR 1
EOF
cat > "$FIX/include/aead/zz2.h" <<'EOF'
int x = AEAD_TEST_CROSS_HDR;
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
if [ "$r" -eq 0 ] && ! echo "$out" | grep -q 'AEAD_TEST_CROSS_HDR'; then
    echo "  ok: AEAD_TEST_CROSS_HDR not reported"
else
    echo "  FAIL: rc=$r"
    echo "$out" | grep AEAD_TEST_CROSS_HDR
    rc=1
fi

echo
echo "=== 3. macro used nowhere -> reported unused ==="
rm -f "$FIX/include/aead/zz2.h"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'AEAD_TEST_CROSS_HDR'; then
    echo "  ok: AEAD_TEST_CROSS_HDR reported"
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


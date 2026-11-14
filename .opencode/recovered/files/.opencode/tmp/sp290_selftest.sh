#!/usr/bin/env bash
# SP290: selftest for check-doc-macro-values.py multi-line value fix.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp290-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/docs/api" "$FIX/include/aead"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-macro-values.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q '142 inlined macro'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-macro-values.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. multi-line header value inlined in doc -> PASS ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
#define AEAD_TEST_NUMBER \
    AEAD_TEST_MAKE(1, 2, 3)
EOF
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
#define AEAD_TEST_NUMBER \
    AEAD_TEST_MAKE(1, 2, 3)
```
EOF
cat > "$FIX/docs/api/x.zh.md" <<'EOF'
```c
#define AEAD_TEST_NUMBER \
    AEAD_TEST_MAKE(1, 2, 3)
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ]; then
    echo "  ok: rc=0"
else
    echo "  FAIL: rc=$r"
    echo "$out" | tail -4
    rc=1
fi

echo
echo "=== 3. multi-line header value, doc has WRONG value -> FAIL ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
#define AEAD_TEST_NUMBER \
    AEAD_TEST_MAKE(9, 9, 9)
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'AEAD_TEST_NUMBER'; then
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


#!/usr/bin/env bash
# SP289: selftest for check-doc-enums.py negative-value fix.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp289-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/docs/api"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-enums.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ]; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-enums.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. header enum with negative values -> resolvable ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef enum aead_test_status {
    AEAD_TEST_ERR_A = -1,
    AEAD_TEST_ERR_B = -2,
    AEAD_TEST_OK = 0
} aead_test_status;
EOF
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
typedef enum aead_test_status {
    AEAD_TEST_ERR_A = -1,
    AEAD_TEST_ERR_B = -2,
    AEAD_TEST_OK = 0
} aead_test_status;
```
EOF
cat > "$FIX/docs/api/x.zh.md" <<'EOF'
```c
typedef enum aead_test_status {
    AEAD_TEST_ERR_A = -1,
    AEAD_TEST_ERR_B = -2,
    AEAD_TEST_OK = 0
} aead_test_status;
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ]; then
    echo "  ok: rc=0"
else
    echo "  FAIL: rc=$r"
    echo "$out" | tail -5
    rc=1
fi

echo
echo "=== 3. doc value mismatch (negative) -> FAIL ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
typedef enum aead_test_status {
    AEAD_TEST_ERR_A = -3,
    AEAD_TEST_ERR_B = -2,
    AEAD_TEST_OK = 0
} aead_test_status;
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'value'; then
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


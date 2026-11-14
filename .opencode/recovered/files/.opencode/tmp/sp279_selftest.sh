#!/usr/bin/env bash
# SP279: selftest for check-doc-pair-consistency.py + check-doc-enum-comments.py.
#
# pair-consistency asserts:
#   1. real tree PASS;
#   2. whitelist entry for a non-differing block -> FAIL;
#   3. whitelist index staleness -> FAIL;
#   4. real differing block -> FAIL.
#
# enum-comments asserts:
#   5. real tree PASS;
#   6. detached comment naming a short member (AEAD_B) -> FAIL;
#   7. detached comment naming a long member (AEAD_LONG) -> FAIL;
#   8. standalone group header (no member name) -> PASS.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp279-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/docs/api" "$FIX/docs" "$FIX/include/aead"

rc=0

echo "=== 1. pair-consistency: real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-pair-consistency.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'RESULT: PASS'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-pair-consistency.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. whitelist for a non-differing block -> FAIL ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
int a;
```
EOF
cat > "$FIX/docs/api/x.zh.md" <<'EOF'
```c
int a;
```
EOF
mut2=$(sed "s#WHITELIST = {#WHITELIST = {'docs/api/x': {0}, #" "$FIX/gate.py")
printf '%s\n' "$mut2" > "$FIX/gate.py"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'whitelist entries \[0\] do not correspond to a code difference'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. whitelist index staleness -> FAIL ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
int a;
```
```c
int b;
```
```c
int c;
```
EOF
cat > "$FIX/docs/api/x.zh.md" <<'EOF'
```c
int a;
```
```c
int B;
```
```c
int c;
```
EOF
mut3=$(sed "s#WHITELIST = {#WHITELIST = {'docs/api/x': {2}, #" "$FIX/gate.py")
printf '%s\n' "$mut3" > "$FIX/gate.py"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'block 1: code differs' && echo "$out" | grep -q 'whitelist entries \[2\] do not correspond'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. real differing block -> FAIL ==="
printf '%s\n' "$mut" > "$FIX/gate.py"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'block 1: code differs'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 5. enum-comments: real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-enum-comments.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'RESULT: PASS'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-enum-comments.py")
printf '%s\n' "$mut" > "$FIX/egate.py"

echo
echo "=== 6. detached comment naming AEAD_B (short) -> FAIL ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef enum aead_x {
    AEAD_A,
    /* Documents the AEAD_B member. */
    AEAD_B
} aead_x;
EOF
out=$(python3 "$FIX/egate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'AEAD_B member'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 7. detached comment naming AEAD_LONG -> FAIL ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef enum aead_x {
    AEAD_LONG,
    /* Documents the AEAD_LONG member. */
    AEAD_LONG2
} aead_x;
EOF
out=$(python3 "$FIX/egate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'AEAD_LONG member'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 8. standalone group header (no member name) -> PASS ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef enum aead_x {
    /* SHA2 family */
    AEAD_LONG,
    AEAD_LONG2
} aead_x;
EOF
out=$(python3 "$FIX/egate.py" 2>&1)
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


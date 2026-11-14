#!/usr/bin/env bash
# SP281: selftest for check-doc-enums.py DEFERRED verification.
#
# Asserts:
#   1. real tree PASS;
#   2. DEFERRED for a real deferred enum -> PASS;
#   3. DEFERRED for an already-identical pair -> FAIL;
#   4. DEFERRED for an enum NOT present -> FAIL;
#   5. real asymmetry (no DEFERRED) -> FAIL.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp281-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/docs/api"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-enums.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'RESULT: PASS'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-enums.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

cat > "$FIX/include/aead/h.h" <<'EOF'
typedef enum { A = 0, B = 1 } aead_x;
EOF

echo
echo "=== 2. DEFERRED for a real deferred enum -> PASS ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
typedef enum { A = 0, B = 1 } aead_x;
```
EOF
cat > "$FIX/docs/api/x.zh.md" <<'EOF'
```c
int y;
```
EOF
mut2=$(printf '%s\n' "$mut" | sed "s|DEFERRED = {|DEFERRED = {'docs/api/x': ('aead_x',),|")
printf '%s\n' "$mut2" > "$FIX/gate.py"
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
echo "=== 3. DEFERRED for an already-identical pair -> FAIL ==="
cat > "$FIX/docs/api/x.zh.md" <<'EOF'
```c
typedef enum { A = 0, B = 1 } aead_x;
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'do not correspond to an en/zh asymmetry (the pair is already identical)'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. DEFERRED for an enum NOT present -> FAIL ==="
cat > "$FIX/docs/api/x.zh.md" <<'EOF'
```c
int y;
```
EOF
mut3=$(printf '%s\n' "$mut" | sed "s|DEFERRED = {|DEFERRED = {'docs/api/x': ('aead_ghost',),|")
printf '%s\n' "$mut3" > "$FIX/gate.py"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'asymmetric'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 5. real asymmetry (no DEFERRED) -> FAIL ==="
printf '%s\n' "$mut" > "$FIX/gate.py"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'asymmetric'; then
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


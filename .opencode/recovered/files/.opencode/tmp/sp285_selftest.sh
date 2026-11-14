#!/usr/bin/env bash
# SP285: selftest for check-doc-signatures.py DECL_STAR support.
#
# Asserts:
#   1. real tree PASS;
#   2. header decl "const char *aead_foo(...)" (no space before name) matched;
#   3. doc decl with wrong return type -> FAIL;
#   4. doc decl with correct signature -> PASS.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp285-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/docs/api"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-signatures.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'semantic signature mismatches: 0'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-signatures.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. header decl with '*' before name -> matched ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
AEAD_API const char *aead_foo(int a);
EOF
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
AEAD_API const char *aead_foo(int a);
```
EOF
cat > "$FIX/docs/api/x.zh.md" <<'EOF'
```c
AEAD_API const char *aead_foo(int a);
```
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
echo "=== 3. doc decl with wrong return type -> FAIL ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
AEAD_API const int *aead_foo(int a);
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'aead_foo'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. doc decl with correct signature -> PASS ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
AEAD_API const char *aead_foo(int a);
```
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
if [ "$rc" -eq 0 ]; then
    echo "SELFTEST: PASS"
else
    echo "SELFTEST: FAIL"
fi
exit "$rc"


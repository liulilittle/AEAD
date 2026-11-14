#!/usr/bin/env bash
# SP278: selftest for check-doc-signatures.py.
#
# Asserts:
#   1. real tree PASS;
#   2. ghost function name -> FAIL;
#   3. wrong signature -> FAIL;
#   4. correct signature -> PASS;
#   5. comment before a declaration does NOT create a ghost (the DECL regex
#      must not match the comment's last word as a function name);
#   6. prose outside code blocks is ignored.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp278-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/docs/api" "$FIX/include/aead"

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

cat > "$FIX/include/aead/h.h" <<'EOF'
AEAD_API int aead_foo(int a, int b);
EOF

echo
echo "=== 2. ghost function name -> FAIL ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
AEAD_API int aead_ghost(int a);
```
EOF
cat > "$FIX/docs/api/x.zh.md" <<'EOF'
```c
AEAD_API int aead_foo(int a, int b);
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'aead_ghost' && echo "$out" | grep -q '<not declared in any public header>'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. wrong signature -> FAIL ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
AEAD_API int aead_foo(long a, int b);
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
echo "=== 4. correct signature -> PASS ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
AEAD_API int aead_foo(int a, int b);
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
echo "=== 5. comment before a declaration -> no ghost ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
```c
/* the prehashed variant (RFC 8032 section 5.2) */
AEAD_API int aead_foo(int a, int b);
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'variant.*not declared'; then
    echo "  FAIL: comment word reported as ghost"
    rc=1
elif [ "$r" -eq 0 ]; then
    echo "  ok: rc=0"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 6. prose outside code blocks ignored ==="
cat > "$FIX/docs/api/x.en.md" <<'EOF'
The function aead_bar(int a) does things.

```c
AEAD_API int aead_foo(int a, int b);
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


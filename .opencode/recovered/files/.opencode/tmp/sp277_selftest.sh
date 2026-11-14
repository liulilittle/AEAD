#!/usr/bin/env bash
# SP277: selftest for check-doc-macro-values.py.
#
# Asserts:
#   1. real tree PASS;
#   2. ghost macro (not in header) -> FAIL;
#   3. wrong value -> FAIL;
#   4. correct value -> PASS;
#   5. uppercase C fence and tilde fence -> both recognised.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp277-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/docs/api" "$FIX/include/aead"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-macro-values.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'RESULT: PASS'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-macro-values.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

cat > "$FIX/include/aead/h.h" <<'EOF'
#define AEAD_FOO 7
#define AEAD_BAR 9
EOF

echo
echo "=== 2. ghost macro -> FAIL ==="
cat > "$FIX/docs/api/x.md" <<'EOF'
```c
#define AEAD_GHOST 1
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'AEAD_GHOST' && echo "$out" | grep -q '<not defined in any public header>'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. wrong value -> FAIL ==="
cat > "$FIX/docs/api/x.md" <<'EOF'
```c
#define AEAD_FOO 8
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'AEAD_FOO'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. correct value -> PASS ==="
cat > "$FIX/docs/api/x.md" <<'EOF'
```c
#define AEAD_FOO 7
#define AEAD_BAR 9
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
echo "=== 5. uppercase C fence + tilde fence -> both recognised ==="
cat > "$FIX/docs/api/x.md" <<'EOF'
```C
#define AEAD_FOO 8
```
~~~
c
#define AEAD_BAR 10
~~~
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'AEAD_FOO' && echo "$out" | grep -q 'AEAD_BAR'; then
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


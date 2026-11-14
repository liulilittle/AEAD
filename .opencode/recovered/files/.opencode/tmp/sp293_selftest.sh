#!/usr/bin/env bash
# SP293: selftest for check-doc-pair-consistency.py (# comments + guide scan).
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp293-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/docs/guide" "$FIX/docs/api"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-pair-consistency.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q '41 en/zh pairs'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-pair-consistency.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. guide pair with # comment difference -> PASS ==="
cat > "$FIX/docs/guide/x.en.md" <<'EOF'
```cmake
target_link_libraries(myapp PRIVATE aead::cxx)   # C++ (pulls in aead)
```
EOF
cat > "$FIX/docs/guide/x.zh.md" <<'EOF'
```cmake
target_link_libraries(myapp PRIVATE aead::cxx)   # C++（自动带 aead）
```
EOF
rm -f "$FIX/docs/api/"*.md
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ]; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. guide pair with CODE difference -> FAIL ==="
cat > "$FIX/docs/guide/x.en.md" <<'EOF'
```cmake
target_link_libraries(myapp PRIVATE aead::aead)
```
EOF
cat > "$FIX/docs/guide/x.zh.md" <<'EOF'
```cmake
target_link_libraries(myapp PRIVATE aead::cxx)
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'block 0'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. api pair with # comment difference -> PASS ==="
rm -f "$FIX/docs/guide/"*.md
cat > "$FIX/docs/api/y.en.md" <<'EOF'
```cmake
set(X 1)   # one
```
EOF
cat > "$FIX/docs/api/y.zh.md" <<'EOF'
```cmake
set(X 1)   # 一
```
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ]; then
    echo "  ok"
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


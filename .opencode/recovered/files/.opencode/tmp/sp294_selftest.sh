#!/usr/bin/env bash
# SP294: selftest for check-doc-commands.py recursive docs scan fix.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp294-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/docs/guide" "$FIX/docs/api" "$FIX/scripts" "$FIX/build/wsl-release-native"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-commands.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ]; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-commands.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. guide doc with NONEXISTENT script -> FAIL ==="
cat > "$FIX/docs/guide/x.en.md" <<'EOF'
Run `bash scripts/no-such-script.sh` to build.
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'no-such-script'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. guide doc with REAL script -> PASS ==="
cat > "$FIX/scripts/real.sh" <<'EOF'
#!/usr/bin/env bash
echo real
EOF
cat > "$FIX/docs/guide/x.en.md" <<'EOF'
Run `bash scripts/real.sh` to build.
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


#!/usr/bin/env bash
# SP300: selftest for check-doc-commands.py ./scripts/ matching.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp300-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/scripts" "$FIX/docs/build"
: > "$FIX/README.md"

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
echo "=== 2. ./scripts/ existing script -> PASS ==="
cat > "$FIX/scripts/a.sh" <<'EOF'
#!/usr/bin/env bash
set -u
EOF
cat > "$FIX/docs/build/v.md" <<'EOF'
Run `./scripts/a.sh` now.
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
echo "=== 3. ./scripts/ missing script -> FAIL ==="
cat > "$FIX/docs/build/v.md" <<'EOF'
Run `./scripts/missing.sh` now.
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'missing.sh'; then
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


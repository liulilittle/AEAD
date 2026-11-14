#!/usr/bin/env bash
# SP298: selftest for check-doc-args.py quote-strip + recursive docs scan.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp298-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/scripts" "$FIX/docs/build" "$FIX/docs/guide"
: > "$FIX/README.md"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-args.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q '102 documented argument'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-args.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. single-quoted command with trailing quote -> accepted ==="
cat > "$FIX/scripts/a.sh" <<'EOF'
#!/usr/bin/env bash
set -u
case "$1" in
    --clean) shift ;;
    *) echo "unknown" >&2; exit 2 ;;
esac
EOF
cat > "$FIX/docs/build/v.md" <<'EOF'
wsl -e bash -lc 'cd /mnt/f/AEAD && ./scripts/a.sh --clean'
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ]; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    echo "$out" | tail -3
    rc=1
fi

echo
echo "=== 3. guide doc with rejected arg -> FAIL ==="
cat > "$FIX/docs/guide/g.md" <<'EOF'
Run `bash scripts/a.sh --bogus` now.
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q -- '--bogus'; then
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


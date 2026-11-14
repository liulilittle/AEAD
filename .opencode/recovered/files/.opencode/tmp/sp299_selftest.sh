#!/usr/bin/env bash
# SP299: selftest for check-doc-values.py (recursive scan + quote strip +
# numeric-guard precedence + negation-pattern recognition).
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp299-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/scripts" "$FIX/docs/build" "$FIX/docs/guide"
: > "$FIX/README.md"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-values.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'documented value'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-values.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. recursive scan: docs/build/ value checked ==="
cat > "$FIX/scripts/a.sh" <<'EOF'
#!/usr/bin/env bash
set -u
case "$1" in
    --mode) shift; MODE="${1:-}" ;;
    *) echo "unknown" >&2; exit 2 ;;
esac
case "${MODE}" in
    fast|slow) ;;
    *) echo "error: --mode must be fast or slow" >&2; exit 2 ;;
esac
EOF
cat > "$FIX/docs/build/v.md" <<'EOF'
Run `./scripts/a.sh --mode bogus` now.
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q -- '--mode'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. negation pattern: --jobs N accepted ==="
cat > "$FIX/scripts/b.sh" <<'EOF'
#!/usr/bin/env bash
set -u
case "$1" in
    --jobs) shift; JOBS="${1:-}" ;;
    *) echo "unknown" >&2; exit 2 ;;
esac
if [ -n "${JOBS}" ]; then
    case "${JOBS}" in
        ''|*[!0-9]*) echo "error: --jobs needs a positive integer" >&2; exit 2 ;;
    esac
    [ "${JOBS}" -gt 0 ] || { echo "error" >&2; exit 2; }
fi
EOF
cat > "$FIX/docs/guide/g.md" <<'EOF'
Run `bash scripts/b.sh --jobs 4` now.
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
if [ "$rc" -eq 0 ]; then
    echo "SELFTEST: PASS"
else
    echo "SELFTEST: FAIL"
fi
exit "$rc"


#!/usr/bin/env bash
# SP276: selftest for check-doc-values.py.
#
# Asserts:
#   1. real tree PASS;
#   2. ${1:-} dispatcher + illegal value -> FAIL;
#   3. while-loop dispatcher + illegal value -> FAIL;
#   4. no dispatcher + value flag -> FAIL;
#   5. legal value -> PASS.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp276-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/docs" "$FIX/scripts"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-values.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'RESULT: PASS'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-values.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

# Script A: ${1:-} dispatcher with a value validation for --mode.
cat > "$FIX/scripts/dollarbrace.sh" <<'EOF'
#!/usr/bin/env bash
# Usage: scripts/dollarbrace.sh [--mode X]
case "${1:-}" in
  --mode) shift; MODE="${1:-}" ;;
  "") ;;
  *) echo "error: unknown" >&2; exit 2 ;;
esac
case "${MODE}" in gcc|clang) ;; *) echo "bad mode" >&2; exit 2 ;; esac
EOF
# Script B: while-loop dispatcher with a value validation.
cat > "$FIX/scripts/whileloop.sh" <<'EOF'
#!/usr/bin/env bash
# Usage: scripts/whileloop.sh [--mode X]
while [ $# -gt 0 ]; do
  case "$1" in
    --mode) shift; MODE="${1:-}" ;;
    *) echo "error: unknown" >&2; exit 2 ;;
  esac
  shift
done
case "${MODE}" in gcc|clang) ;; *) echo "bad mode" >&2; exit 2 ;; esac
EOF
# Script C: no dispatcher at all.
cat > "$FIX/scripts/nodisp.sh" <<'EOF'
#!/usr/bin/env bash
# Usage: scripts/nodisp.sh [--mode X]
echo hi
EOF

echo
echo "=== 2. \${1:-} dispatcher + illegal value -> FAIL ==="
printf 'bash scripts/dollarbrace.sh --mode bogus\n' > "$FIX/README.md"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q "dollarbrace.sh --mode='bogus' is not a legal value"; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. while-loop dispatcher + illegal value -> FAIL ==="
printf 'bash scripts/whileloop.sh --mode bogus\n' > "$FIX/README.md"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q "whileloop.sh --mode='bogus' is not a legal value"; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. no dispatcher + value flag -> FAIL ==="
printf 'bash scripts/nodisp.sh --mode bogus\n' > "$FIX/README.md"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'has no case "\$1" dispatcher'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 5. legal value -> PASS ==="
printf 'bash scripts/dollarbrace.sh --mode gcc\n' > "$FIX/README.md"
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


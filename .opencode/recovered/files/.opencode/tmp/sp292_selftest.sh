#!/usr/bin/env bash
# SP292: selftest for check-doc-args.py Usage-continuation fix.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp292-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/scripts" "$FIX/docs" "$FIX/README.md"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-args.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ]; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-args.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. Usage continuation flag accepted by dispatcher -> PASS ==="
cat > "$FIX/scripts/a.sh" <<'EOF'
# Usage:
#   scripts/a.sh [--foo]
#                [--bar]
set -u
case "$1" in
    --foo) shift ;;
    --bar) shift ;;
    *) echo "unknown" >&2; exit 2 ;;
esac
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
echo "=== 3. Usage continuation flag REJECTED by dispatcher -> FAIL ==="
cat > "$FIX/scripts/a.sh" <<'EOF'
# Usage:
#   scripts/a.sh [--foo]
#                [--bar]
set -u
case "$1" in
    --foo) shift ;;
    *) echo "unknown" >&2; exit 2 ;;
esac
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q -- '--bar'; then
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


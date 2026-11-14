#!/usr/bin/env bash
# SP275: selftest for check-doc-args.py.
#
# Asserts:
#   1. real tree PASS;
#   2. no-dispatcher script + documented arg -> FAIL;
#   3. Usage declares a flag the dispatcher rejects -> FAIL;
#   4. while-loop dispatcher recognised (documented arg accepted);
#   5. dispatcher accepts the documented arg -> PASS.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp275-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/docs" "$FIX/scripts"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-args.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'RESULT: PASS'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-args.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. no dispatcher + documented arg -> FAIL ==="
cat > "$FIX/scripts/nodisp.sh" <<'EOF'
#!/usr/bin/env bash
# Usage: scripts/nodisp.sh [--keep]
echo hi
EOF
printf 'bash scripts/nodisp.sh --keep\n' > "$FIX/README.md"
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
echo "=== 3. Usage declares --keep, dispatcher rejects it -> FAIL ==="
cat > "$FIX/scripts/nodisp.sh" <<'EOF'
#!/usr/bin/env bash
# Usage: scripts/nodisp.sh [--keep]
case "$1" in
  *) echo "error: unknown" >&2; exit 2 ;;
esac
echo hi
EOF
printf '# no invocations\n' > "$FIX/README.md"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q "Usage declares '--keep' but the dispatcher rejects it"; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. while-loop dispatcher recognised -> PASS ==="
cat > "$FIX/scripts/nodisp.sh" <<'EOF'
#!/usr/bin/env bash
# Usage: scripts/nodisp.sh [--keep]
while [ $# -gt 0 ]; do
    case "$1" in
        --keep) ;;
        *) echo "error: unknown" >&2; exit 2 ;;
    esac
    shift
done
echo hi
EOF
printf 'bash scripts/nodisp.sh --keep\n' > "$FIX/README.md"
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
echo "=== 5. dispatcher accepts the documented arg -> PASS ==="
cat > "$FIX/scripts/nodisp.sh" <<'EOF'
#!/usr/bin/env bash
# Usage: scripts/nodisp.sh [--keep]
case "$1" in
  --keep) ;;
  *) echo "error: unknown" >&2; exit 2 ;;
esac
echo hi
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


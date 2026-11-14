#!/usr/bin/env bash
# SP280: selftest for check-doc-macro-usage.py empty-reason detection.
#
# Uses the REAL tree (the gate's all_text() scans scripts/, so a fixture that
# copies only include/ would misreport the other whitelisted macros as "not
# defined").  We append one empty-reason entry for a real, unused macro and
# assert the gate FAILs naming it.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp280-selftest"
rm -rf "$FIX"
mkdir -p "$FIX"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-macro-usage.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'RESULT: PASS'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 2. empty reason -> FAIL ==="
# Copy the whole tree (all_text scans src/tests/bench/docs/scripts).
for d in include src tests bench docs scripts; do
    cp -r "$ROOT/$d" "$FIX/$d"
done
mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-macro-usage.py")
old=$(printf '%s\n' "$mut" | grep -A1 'AEAD_TLS_HS_MSG_HELLO_REQUEST:')
# Insert an empty-reason entry.
mut2=$(printf '%s\n' "$mut" | sed "s|    'AEAD_TLS_HS_MSG_HELLO_REQUEST':|    'AEAD_TLS_HRR_RANDOM_BYTES': '',\n    'AEAD_TLS_HS_MSG_HELLO_REQUEST':|")
printf '%s\n' "$mut2" > "$FIX/gate.py"
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'AEAD_TLS_HRR_RANDOM_BYTES has an empty reason'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. non-empty reason -> PASS for that entry ==="
# Restore the original (all reasons non-empty) and confirm PASS.
printf '%s\n' "$mut" > "$FIX/gate.py"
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


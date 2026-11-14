#!/usr/bin/env bash
# SP273: selftest for the documentation/code gates registration.
#
# Asserts three things:
#   1. build-all.sh invokes the aggregate stage;
#   2. the aggregate runs on the real tree and passes;
#   3. the aggregate PROPAGATES a gate failure (inject a failing gate -> rc=1);
#   4. a gate dropped from the aggregate's list is no longer run (inject a
#      failing gate under that name -> rc=0).
set -u
ROOT=/mnt/f/AEAD
BK="$ROOT/.opencode/backups/sp273"
mkdir -p "$BK"

rc=0

echo "=== 1. build-all.sh invokes the aggregate stage ==="
if grep -q 'run_stage "documentation/code gates" ./scripts/check-doc-gates.sh' \
        "$ROOT/scripts/build-all.sh"; then
    echo "  ok: stage registered"
else
    echo "  FAIL: stage not registered"
    rc=1
fi

echo
echo "=== 2. aggregate passes on the real tree ==="
out=$(bash "$ROOT/scripts/check-doc-gates.sh" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ]; then
    echo "  ok: rc=0"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 3. aggregate propagates a gate failure ==="
cp "$ROOT/scripts/check-doc-macro-usage.py" "$BK/check-doc-macro-usage.py.bak"
printf '#!/usr/bin/env python3\nimport sys\nprint("injected failure")\nsys.exit(1)\n' \
    > "$ROOT/scripts/check-doc-macro-usage.py"
out=$(bash "$ROOT/scripts/check-doc-gates.sh" 2>&1)
r=$?
echo "$out" | tail -1
cp "$BK/check-doc-macro-usage.py.bak" "$ROOT/scripts/check-doc-macro-usage.py"
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'check-doc-macro-usage.py'; then
    echo "  ok: rc=$r, failure propagated"
else
    echo "  FAIL: rc=$r (expected non-zero)"
    rc=1
fi

echo
echo "=== 4. a dropped gate is not run ==="
cp "$ROOT/scripts/check-doc-gates.sh" "$BK/check-doc-gates.sh.bak"
sed -i '/check-doc-macro-usage\.py/d' "$ROOT/scripts/check-doc-gates.sh"
printf '#!/usr/bin/env python3\nimport sys\nprint("injected failure")\nsys.exit(1)\n' \
    > "$ROOT/scripts/check-doc-macro-usage.py"
out=$(bash "$ROOT/scripts/check-doc-gates.sh" 2>&1)
r=$?
cp "$BK/check-doc-gates.sh.bak" "$ROOT/scripts/check-doc-gates.sh"
cp "$BK/check-doc-macro-usage.py.bak" "$ROOT/scripts/check-doc-macro-usage.py"
if [ "$r" -eq 0 ] && ! echo "$out" | grep -q 'injected failure'; then
    echo "  ok: dropped gate not run, rc=0"
else
    echo "  FAIL: rc=$r, output contains injected failure"
    rc=1
fi

echo
if [ "$rc" -eq 0 ]; then
    echo "SELFTEST: PASS"
else
    echo "SELFTEST: FAIL"
fi
exit "$rc"


#!/usr/bin/env bash
# SP305: selftest for the unified blocks() (supports ``` and ~~~).
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp305-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/docs" "$FIX/scripts"
: > "$FIX/README.md"

rc=0

echo "=== 1. real tree: all four gates PASS ==="
for g in check-doc-enums.py check-doc-structs.py check-doc-typedefs.py check-doc-signatures.py; do
    out=$(python3 "$ROOT/scripts/$g" 2>&1)
    r=$?
    echo "  $g: $(echo "$out" | tail -1)"
    if [ "$r" -ne 0 ]; then
        rc=1
    fi
done

echo
echo "=== 2. shared blocks supports ``` and ~~~ ==="
python3 "$ROOT/.opencode/tmp/sp305_helper.py" "$ROOT"
if [ $? -ne 0 ]; then
    echo "  FAIL"
    rc=1
fi

echo
if [ "$rc" -eq 0 ]; then
    echo "SELFTEST: PASS"
else
    echo "SELFTEST: FAIL"
fi
exit "$rc"


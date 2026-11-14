#!/usr/bin/env bash
# SP301: selftest for check-doc-orphans.py examples/ scan.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp301-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/src" "$FIX/tests" "$FIX/docs" "$FIX/bench" "$FIX/examples"
: > "$FIX/README.md"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-orphans.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ]; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-orphans.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. macro used only in examples/ -> NOT an orphan ==="
cat > "$FIX/include/aead/a.h" <<'EOF'
#pragma once
#define AEAD_ONLY_EXAMPLES 1
#define AEAD_TRUE_ORPHAN 2
EOF
cat > "$FIX/examples/e.c" <<'EOF'
int main(void) { return AEAD_ONLY_EXAMPLES; }
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -3
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'AEAD_TRUE_ORPHAN' && ! echo "$out" | grep -q 'AEAD_ONLY_EXAMPLES'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    echo "$out" | tail -6
    rc=1
fi

echo
if [ "$rc" -eq 0 ]; then
    echo "SELFTEST: PASS"
else
    echo "SELFTEST: FAIL"
fi
exit "$rc"


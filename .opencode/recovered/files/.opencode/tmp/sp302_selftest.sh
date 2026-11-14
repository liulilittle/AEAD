#!/usr/bin/env bash
# SP302: selftest for check-doc-orphans.py single-source whitelist import.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp302-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/src" "$FIX/tests" "$FIX/docs" "$FIX/bench" "$FIX/examples" "$FIX/scripts"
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
# copy the macro-usage module so the import resolves
cp "$ROOT/scripts/check-doc-macro-usage.py" "$FIX/scripts/check-doc-macro-usage.py"
sed -i "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$FIX/scripts/check-doc-macro-usage.py"

echo
echo "=== 2. KNOWN follows the imported WHITELIST ==="
cat > "$FIX/include/aead/a.h" <<'EOF'
#pragma once
#define AEAD_TEST_ORPHAN 1
#define AEAD_TEST_WHITELISTED 2
EOF
# add AEAD_TEST_WHITELISTED to the imported whitelist
python3 - "$FIX/scripts/check-doc-macro-usage.py" <<'PYEOF'
import io, sys
p = sys.argv[1]
s = io.open(p, encoding='utf-8', newline='').read()
s = s.replace(
    "    'AEAD_TLS_HS_MSG_HELLO_REQUEST':\n"
    "        'handshake message type 0; completes the AEAD_TLS_HS_MSG_* set',\n"
    "}",
    "    'AEAD_TLS_HS_MSG_HELLO_REQUEST':\n"
    "        'handshake message type 0; completes the AEAD_TLS_HS_MSG_* set',\n"
    "    'AEAD_TEST_WHITELISTED':\n"
    "        'selftest entry',\n"
    "}")
io.open(p, 'w', encoding='utf-8', newline='').write(s)
PYEOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -4
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'AEAD_TEST_ORPHAN' && ! echo "$out" | grep -q 'AEAD_TEST_WHITELISTED'; then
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


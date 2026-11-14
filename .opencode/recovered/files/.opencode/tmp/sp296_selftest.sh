#!/usr/bin/env bash
# SP296: selftest for check-doc-field-comments.py full-missing-list fix.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp296-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/include/aead" "$FIX/docs/api"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-doc-field-comments.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'aead_aead_params.*missing: mode, key, siv_key, raw_key, nonce, nonce_len, ad, ad_count, in, in_len, out, out_cap, tag, tag_len, flags'; then
    echo "  ok: full list shown"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-field-comments.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. struct with 8 un-commented fields -> all 8 shown ==="
cat > "$FIX/include/aead/h.h" <<'EOF'
typedef struct aead_test_ctx {
    uint8_t a;
    uint8_t b;
    uint8_t c;
    uint8_t d;
    uint8_t e;
    uint8_t f;
    uint8_t g;
    uint8_t h;
} aead_test_ctx;
EOF
cat > "$FIX/docs/api/x.md" <<'EOF'
# aead_test_ctx
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | grep 'missing:'
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'missing: a, b, c, d, e, f, g, h'; then
    echo "  ok: all 8 shown"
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


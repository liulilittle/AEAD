#!/usr/bin/env bash
# SP286: selftest for check-internal-comments.py multi-line + body-skip fix.
set -u
ROOT=/mnt/f/AEAD
FIX="$ROOT/.opencode/tmp/sp286-selftest"
rm -rf "$FIX"
mkdir -p "$FIX/src"

rc=0

echo "=== 1. real tree PASS ==="
out=$(python3 "$ROOT/scripts/check-internal-comments.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'with no covering comment: 0'; then
    echo "  ok"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-internal-comments.py")
printf '%s\n' "$mut" > "$FIX/gate.py"

echo
echo "=== 2. brace-on-next-line inline with comment -> PASS ==="
cat > "$FIX/src/a.h" <<'EOF'
/* A comment. */
static inline void f(int a)
{
    (void)a;
}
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
echo "=== 3. brace-on-next-line inline WITHOUT comment -> FAIL ==="
cat > "$FIX/src/a.h" <<'EOF'
static inline void f(int a)
{
    (void)a;
}
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'f'; then
    echo "  ok: rc=$r"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 4. family: comment above first member covers body + later members ==="
cat > "$FIX/src/a.h" <<'EOF'
/* The zip family: interleave low halves into *lo, high into *hi. */
static inline void zip16(uint8x16_t a, uint8x16_t b,
                         uint8x16_t *lo, uint8x16_t *hi)
{
    *lo = a;
    *hi = b;
}

static inline void zip32(uint8x16_t a, uint8x16_t b,
                         uint8x16_t *lo, uint8x16_t *hi)
{
    *lo = a;
    *hi = b;
}
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -eq 0 ] && echo "$out" | grep -q 'with no covering comment: 0'; then
    echo "  ok: rc=0"
else
    echo "  FAIL: rc=$r"
    rc=1
fi

echo
echo "=== 5. #define between family members breaks the run -> FAIL ==="
cat > "$FIX/src/a.h" <<'EOF'
/* The zip family. */
static inline void zip16(uint8x16_t a, uint8x16_t b,
                         uint8x16_t *lo, uint8x16_t *hi)
{
    *lo = a;
    *hi = b;
}

#define ZIP32 1

static inline void zip32(uint8x16_t a, uint8x16_t b,
                         uint8x16_t *lo, uint8x16_t *hi)
{
    *lo = a;
    *hi = b;
}
EOF
out=$(python3 "$FIX/gate.py" 2>&1)
r=$?
echo "$out" | tail -1
if [ "$r" -ne 0 ] && echo "$out" | grep -q 'zip32'; then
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


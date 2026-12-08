#!/usr/bin/env bash
# Red/green evidence for SIGILL classification in scripts/qemu-matrix.sh.
# Builds a deliberately AES-NI-only probe binary, then shows:
#   1. the matrix classifies its traps as SIGILL(unexpected) and fails, and
#   2. with an expectation manifest it classifies them as SIGILL(expected).
set -u
cd "$(cd "$(dirname "$0")/.." && pwd)" || exit 1

PROBE_DIR=/tmp/sigill
mkdir -p "$PROBE_DIR"

cat > "$PROBE_DIR/aes_probe.c" <<'EOF'
#include <wmmintrin.h>
#include <stdio.h>
int main(void)
{
    __m128i k = _mm_setzero_si128();
    __m128i b = _mm_setzero_si128();
    b = _mm_aesenc_si128(b, k);
    printf("%d\n", _mm_cvtsi128_si32(b));
    return 0;
}
EOF

gcc -O1 -maes "$PROBE_DIR/aes_probe.c" -o "$PROBE_DIR/test_isa_probe"

echo "### probe built with -maes (AES-NI only, no runtime dispatch)"
echo
echo "### 1. no expectation manifest: traps must be SIGILL(unexpected) and fail"
echo "\$ scripts/qemu-matrix.sh --native-build /tmp/sigill --arm-build /nonexistent --backends soft --only isa"
./scripts/qemu-matrix.sh --native-build "$PROBE_DIR" --arm-build /nonexistent --backends soft --only isa
echo "exit=$?"
echo
echo "### 2. with an expectation manifest: traps must be SIGILL(expected) and pass"
printf 'test_isa_probe qemu64,Nehalem\n' > /tmp/sigill.expect
echo "\$ AEAD_QEMU_EXPECT=/tmp/sigill.expect scripts/qemu-matrix.sh --native-build /tmp/sigill --arm-build /nonexistent --backends soft --only isa"
AEAD_QEMU_EXPECT=/tmp/sigill.expect \
    ./scripts/qemu-matrix.sh --native-build "$PROBE_DIR" --arm-build /nonexistent --backends soft --only isa
echo "exit=$?"
echo
echo "### 3. backend verifier detects the same AES instruction statically"
echo "\$ scripts/qemu-verify-backend.sh --binary /tmp/sigill/test_isa_probe --lib /nonexistent.a --cpu max"
./scripts/qemu-verify-backend.sh --binary "$PROBE_DIR/test_isa_probe" \
    --lib /nonexistent.a --cpu max --log-dir /tmp/sigill/verify
echo "exit=$?"

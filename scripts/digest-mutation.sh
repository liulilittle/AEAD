#!/usr/bin/env bash
#
# Mutation red-proofs for the digest layer.
#
# Each mutation edits one constant in a source file, rebuilds the KAT binary,
# and asserts the test FAILS.  The file is restored from a copy afterwards and
# the same binary must PASS again (green).  Nothing is committed and no git
# command is used, so a concurrent agent's uncommitted work is untouched.
#
# Usage: scripts/digest-mutation.sh
#
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.." || exit 1

BUILD=build/wsl-release-native
KAT=$BUILD/tests/digest/test_digest_kat
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

# A mutation must be observed by the tier that actually contains the mutated
# kernel.  Pinning every run to AEAD_DIGEST_BACKEND=soft is what made the
# accelerated kernels unprovable: breaking src/x86/sha256_shani.c left the
# soft-forced KAT green (measured: soft rc=0, default rc=1).  Each entry below
# therefore declares the tier it belongs to, and that tier is forced instead.
run_kat() {
    local tier="$1"
    if [ -x "$KAT" ]; then
        AEAD_DIGEST_BACKEND="$tier" "$KAT" >"$TMP/out" 2>&1
        return $?
    fi
    return 99
}

mutate() {
    local name="$1" tier="$2" file="$3" from="$4" to="$5"
    cp "$file" "$TMP/backup"
    python3 - "$file" "$from" "$to" <<'PY'
import sys
path, old, new = sys.argv[1], sys.argv[2], sys.argv[3]
s = open(path).read()
if s.count(old) != 1:
    sys.stderr.write("mutation anchor not unique (%d)\n" % s.count(old))
    sys.exit(2)
open(path, 'w').write(s.replace(old, new, 1))
PY
    if [ $? -ne 0 ]; then
        echo "MUTATION-SETUP-FAILED $name"
        cp "$TMP/backup" "$file"
        return 1
    fi
    if ! cmake --build "$BUILD" --target test_digest_kat >"$TMP/build" 2>&1; then
        echo "MUTATION $name: build failed (counts as detected)"
        cp "$TMP/backup" "$file"
        cmake --build "$BUILD" --target test_digest_kat >/dev/null 2>&1
        return 0
    fi
    if run_kat "$tier"; then
        echo "MUTATION $name [$tier]: NOT DETECTED (test still green) <-- RED PROOF MISSING"
        cp "$TMP/backup" "$file"
        cmake --build "$BUILD" --target test_digest_kat >/dev/null 2>&1
        return 1
    fi
    echo "MUTATION $name [$tier]: RED (test failed as expected)"
    cp "$TMP/backup" "$file"
    cmake --build "$BUILD" --target test_digest_kat >"$TMP/build2" 2>&1
    if run_kat "$tier"; then
        echo "RESTORE $name [$tier]: GREEN"
        return 0
    fi
    echo "RESTORE $name [$tier]: STILL RED <-- restore failed"
    return 1
}

fails=0

# 1. SHA-256 round constant: K[0] 0x428a2f98 -> 0x428a2f99.
mutate "sha256-k0" soft src/soft/sha256_soft.c \
    '0x428a2f98u, 0x71374491u' '0x428a2f99u, 0x71374491u' || fails=$((fails+1))

# 2. SHA-512/256 IV: flip one bit of the first word.
mutate "sha512-256-iv" soft src/soft/digest_api.c \
    '0x22312194fc2bf72cull' '0x22312194fc2bf72dull' || fails=$((fails+1))

# 3. Keccak round constant 0 of the portable permutation.
mutate "keccak-rc0" soft src/soft/sha3_soft.c \
    '0x0000000000000001ull, 0x0000000000008082ull' \
    '0x0000000000000002ull, 0x0000000000008082ull' || fails=$((fails+1))

# 4. BLAKE2b parameter-block XOR: wrong digest length in the parameter word.
mutate "blake2b-param" soft src/soft/digest_api.c \
    'ivb[0] ^ (0x01010000ull ^ (uint64_t)outlen)' \
    'ivb[0] ^ (0x01010001ull ^ (uint64_t)outlen)' || fails=$((fails+1))

# 5. MD5 rotation table entry.
mutate "md5-s3" soft src/soft/md5_soft.c \
    'AEAD_MD5_S(AEAD_MD5_F3, c, d, a, b, 15, 46, 16u);' \
    'AEAD_MD5_S(AEAD_MD5_F3, c, d, a, b, 15, 46, 17u);' || fails=$((fails+1))

# 6-8. Accelerated tiers.  Each of these is invisible to a soft-forced run,
# which is exactly the gap this loop closes: the KAT is run with the tier under
# test forced explicitly.
mutate "sha256-k0-shani" shani src/x86/sha256_shani.c \
    '0x428a2f98u, 0x71374491u' '0x428a2f99u, 0x71374491u' || fails=$((fails+1))

mutate "sha512-k0-avx2" avx2 src/x86/sha512_avx2.c \
    '0x428a2f98d728ae22ull, 0x7137449123ef65cdull' \
    '0x428a2f98d728ae23ull, 0x7137449123ef65cdull' || fails=$((fails+1))

mutate "md5-k0-avx2" avx2 src/x86/md5_avx2.c \
    '0xd76aa478u, 0xe8c7b756u' '0xd76aa479u, 0xe8c7b756u' || fails=$((fails+1))

# 9. SHA-3 AVX-512 tier.  This one cannot be reached through the default
# selection: aead_digest_auto_skips_avx512() deliberately keeps the AVX-512
# Keccak kernel out of auto (see the measured note in src/soft/digest_api.c),
# so only AEAD_DIGEST_BACKEND=avx512 exercises it.  Measured: with RC[0]
# corrupted, default rc=0 while avx512 rc=1.
mutate "sha3-rc0-avx512" avx512 src/x86/sha3_avx512.c \
    '0x0000000000000001ull, 0x0000000000008082ull' \
    '0x0000000000000002ull, 0x0000000000008082ull' || fails=$((fails+1))

# 10. SHA-3 BMI1 tier.  Unlike the AVX-512 kernel this one IS what auto picks
# for SHA-3/SHAKE, so the default run does catch it (measured: default rc=1).
# The entry still pins the tier explicitly, because the detection would
# otherwise depend on auto's policy continuing to prefer BMI: if auto ever
# moved to another tier, this kernel would silently drop out of the gate.
mutate "sha3-rc0-bmi" bmi src/x86/sha3_bmi.c \
    '0x0000000000000001ull, 0x0000000000008082ull' \
    '0x0000000000000002ull, 0x0000000000008082ull' || fails=$((fails+1))

echo
if [ "$fails" -ne 0 ]; then
    echo "RESULT: FAIL ($fails mutation(s) not detected or not restored)"
    exit 1
fi
echo "RESULT: PASS (10 mutations red, 10 restores green)"
exit 0

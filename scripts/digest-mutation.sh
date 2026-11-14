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

# AEAD_DIGEST_BACKEND=soft forces the portable kernels.  Without it a mutation
# in e.g. sha256_soft.c would be invisible on a CPU that dispatches to SHA-NI.
run_kat() {
    if [ -x "$KAT" ]; then
        AEAD_DIGEST_BACKEND=soft "$KAT" >"$TMP/out" 2>&1
        return $?
    fi
    return 99
}

mutate() {
    local name="$1" file="$2" from="$3" to="$4"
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
    if run_kat; then
        echo "MUTATION $name: NOT DETECTED (test still green) <-- RED PROOF MISSING"
        cp "$TMP/backup" "$file"
        cmake --build "$BUILD" --target test_digest_kat >/dev/null 2>&1
        return 1
    fi
    echo "MUTATION $name: RED (test failed as expected)"
    cp "$TMP/backup" "$file"
    cmake --build "$BUILD" --target test_digest_kat >"$TMP/build2" 2>&1
    if run_kat; then
        echo "RESTORE $name: GREEN"
        return 0
    fi
    echo "RESTORE $name: STILL RED <-- restore failed"
    return 1
}

fails=0

# 1. SHA-256 round constant: K[0] 0x428a2f98 -> 0x428a2f99.
mutate "sha256-k0" src/soft/sha256_soft.c \
    '0x428a2f98u, 0x71374491u' '0x428a2f99u, 0x71374491u' || fails=$((fails+1))

# 2. SHA-512/256 IV: flip one bit of the first word.
mutate "sha512-256-iv" src/soft/digest_api.c \
    '0x22312194fc2bf72cull' '0x22312194fc2bf72dull' || fails=$((fails+1))

# 3. Keccak round constant 0 of the portable permutation.
mutate "keccak-rc0" src/soft/sha3_soft.c \
    '0x0000000000000001ull, 0x0000000000008082ull' \
    '0x0000000000000002ull, 0x0000000000008082ull' || fails=$((fails+1))

# 4. BLAKE2b parameter-block XOR: wrong digest length in the parameter word.
mutate "blake2b-param" src/soft/digest_api.c \
    'ivb[0] ^ (0x01010000ull ^ (uint64_t)outlen)' \
    'ivb[0] ^ (0x01010001ull ^ (uint64_t)outlen)' || fails=$((fails+1))

# 5. MD5 rotation table entry.
mutate "md5-s3" src/soft/md5_soft.c \
    'AEAD_MD5_S(AEAD_MD5_F3, c, d, a, b, 15, 46, 16u);' \
    'AEAD_MD5_S(AEAD_MD5_F3, c, d, a, b, 15, 46, 17u);' || fails=$((fails+1))

echo
if [ "$fails" -ne 0 ]; then
    echo "RESULT: FAIL ($fails mutation(s) not detected or not restored)"
    exit 1
fi
echo "RESULT: PASS (5 mutations red, 5 restores green)"
exit 0

#!/usr/bin/env bash
#
# Mutation red-proofs for the AEAD and mode layers.
#
# Sibling of scripts/digest-mutation.sh, and written for the same reason: a test
# that passes on the first try may simply be unable to fail.  Each mutation
# below edits one expression in one source file, rebuilds only the affected
# test target, and asserts that test FAILS.  The file is then restored from a
# copy and the same binary must PASS again.  Nothing is committed and no git
# command is used, so a concurrent agent's uncommitted work is untouched.
#
# The mutations were chosen to cover paths that the rest of the suite cannot
# reach:
#
#   * accelerated AEAD decrypt -- every other AEAD test builds its key with
#     tests/aead/test_key_fixture.h, which pins AEAD_BACKEND_SOFT.  Only
#     test_aead_backend_parity reaches an accelerated decrypt, and before it
#     learned to call open() it reached nothing at all.
#   * the CBC padded-decrypt bulk gate -- its one-block-delay invariant is the
#     reason a 30x performance cliff existed, and getting the boundary wrong
#     shifts the whole stream by one block, which is invisible to a test that
#     only checks the final length.
#
# Usage: scripts/aead-mutation.sh
#
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.." || exit 1

BUILD=${AEAD_MUTATION_BUILD:-build/wsl-release-native}
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

fails=0
ran=0

# mutate <label> <file> <test-target> <python-statement>
#
# The python snippet receives the file path as sys.argv[1] and must perform the
# edit itself, exiting non-zero if its anchor is not unique.
mutate() {
    local label="$1" file="$2" target="$3" code="$4"
    local exe
    exe=$(find "$BUILD" -name "test_${target}" -type f | head -1)

    if [ -z "$exe" ] || [ ! -x "$exe" ]; then
        echo "SKIP $label: test binary test_${target} not built in $BUILD"
        return 0
    fi

    cp "$file" "$TMP/backup" || return 1
    if ! python3 - "$file" "$code" <<'PY'
import sys
path, code = sys.argv[1], sys.argv[2]
s = open(path, encoding="utf-8").read()
ns = {"s": s}
exec(code, ns)
out = ns["s"]
if out == s:
    sys.stderr.write("mutation made no change\n")
    sys.exit(2)
open(path, "w", encoding="utf-8", newline="\n").write(out)
PY
    then
        echo "MUTATION-SETUP-FAILED $label"
        cp "$TMP/backup" "$file"
        fails=$((fails + 1))
        return 1
    fi

    ran=$((ran + 1))

    if ! cmake --build "$BUILD" --target "test_${target}" >"$TMP/build" 2>&1; then
        # A mutation that does not compile still proves the build depends on
        # that code, but it is a weaker signal than a runtime failure, so say so.
        echo "MUTATION $label: build failed (weak detection)"
    elif "$exe" >"$TMP/out" 2>&1; then
        echo "MUTATION $label: NOT DETECTED (test still green) <-- RED PROOF MISSING"
        sed -n '1,6p' "$TMP/out" | sed 's/^/    /'
        fails=$((fails + 1))
    else
        echo "MUTATION $label: RED (test failed as expected)"
    fi

    cp "$TMP/backup" "$file"
    if cmake --build "$BUILD" --target "test_${target}" >"$TMP/build2" 2>&1 \
       && "$exe" >"$TMP/out2" 2>&1; then
        echo "RESTORE $label: GREEN"
    else
        echo "RESTORE $label: STILL RED <-- restore failed"
        fails=$((fails + 1))
    fi
}

# ---------------------------------------------------------------------------
# 1. AES-GCM fused decrypt: fold the wrong bytes into GHASH.
#
# The decrypt branch must fold the CIPHERTEXT, before the plaintext overwrite.
# XOR-ing a constant into the first folded register keeps the CTR keystream
# intact, so the plaintext still comes out right and only the tag is wrong --
# exactly the failure a seal-only test cannot see.
# ---------------------------------------------------------------------------
mutate "gcm-decrypt-fold" src/x86/gcm_vaes512.c aead_backend_parity '
old = "            p0 = aead_gv_rev512(b0);"
new = old + "\n            p0 = _mm512_xor_si512(p0, _mm512_set1_epi32(1));"
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new, 1)
'

# ---------------------------------------------------------------------------
# 2. AES-GCM fused decrypt: overwrite before folding (the in-place hazard).
#
# With out != in this still produces the right plaintext, but with out == in the
# GHASH now sees plaintext instead of ciphertext and the tag fails.  Only an
# in-place decrypt test distinguishes it from the separate-buffer case.
# ---------------------------------------------------------------------------
mutate "gcm-decrypt-inplace" src/x86/gcm_vaes512.c aead_backend_parity '
old = """            p0 = aead_gv_rev512(b0);"""
new = """            _mm512_storeu_si512((void *)(out + off),
                                _mm512_xor_si512(b0, v[0]));
            b0 = _mm512_loadu_si512((const void *)(out + off));
            p0 = aead_gv_rev512(b0);"""
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new, 1)
'

# ---------------------------------------------------------------------------
# 3. CBC padded decrypt: bulk region covers EVERY block.
#
# The scalar loop needs at least one block after the bulk region to leave
# `hold` populated the way final() expects.  Letting the bulk kernel take all
# of them leaves `hold` empty (or stale) at final() time.
#
# NOTE: the boundary is deliberately not mutated to `blocks - 1`.  That change
# is semantically EQUIVALENT -- the bulk kernel takes one more block and the
# scalar loop one fewer, but the emitted bytes and the final `hold` state are
# identical, so no correct test can distinguish it.  Mutating to `blocks` does
# remove the required scalar tail, which is a real defect.
# ---------------------------------------------------------------------------
mutate "cbc-padded-bulk-boundary" src/modes/aead_stream.c modes_modes '
old = """            nbytes = (blocks < 3u) ? 0u
                                   : (blocks - 2u) * AEAD_BLOCK_BYTES;"""
new = """            nbytes = blocks * AEAD_BLOCK_BYTES;"""
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new, 1)
'

# ---------------------------------------------------------------------------
# 4. AES-GCM fused kernel: first counter block one ahead.
#
# `GCM_CTR_OFF(0)` is the offset of the first counter block in the group.
# Shifting it to 1 desynchronises the keystream for the whole group.  This is
# the class of defect that passed all 51 ctest targets before the parity test
# existed (D-2026-10-22-65), so it guards the regression that motivated this
# file.
# ---------------------------------------------------------------------------
mutate "gcm-counter-offbyone" src/x86/gcm_vaes512.c aead_backend_parity '
old = "v[0] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(0)), bs);"
new = "v[0] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(1)), bs);"
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new, 1)
'

# ---------------------------------------------------------------------------
# 5. CBC padded decrypt: drop the pending-`hold` flush before the bulk region.
#
# This is the defect that was actually shipped: on the second and later
# update() calls of a fragmented padded decrypt, the held block's plaintext
# landed AFTER the bulk kernel's output instead of before it, permuting the
# whole message.  A single-update() test cannot see it, because on the first
# call `hold` is empty.
# ---------------------------------------------------------------------------
mutate "cbc-pending-hold-flush" src/modes/aead_stream.c modes_modes '
old = """        if (hold_last && s->have != 0u) {
            memcpy(out, s->hold, AEAD_BLOCK_BYTES);
            produced += AEAD_BLOCK_BYTES;
            s->have = 0u;
            aead_secure_zero(s->hold, AEAD_BLOCK_BYTES);
        }

"""
assert s.count(old) == 1, s.count(old)
s = s.replace(old, "", 1)
'

# ---------------------------------------------------------------------------
# 6. Fragmented streaming AEAD: same GCM decrypt-fold defect, but reached
#    through aead_any_stream_* with the plaintext chopped into 2 and 3 pieces.
#
# The parity test drives one-shot open(); this target drives the streaming API
# with fragments that straddle block and vector boundaries.  A fused kernel that
# is wrong for fragmented input but right for whole-buffer input (or vice versa)
# shows up only here.
# ---------------------------------------------------------------------------
mutate "gcm-fragment-fold" src/x86/gcm_vaes512.c aead_fragment_consistency '
old = "            p0 = aead_gv_rev512(b0);"
new = old + "\n            p0 = _mm512_xor_si512(p0, _mm512_set1_epi32(1));"
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new, 1)
'

# ---------------------------------------------------------------------------
# 7. SM4-GCM must not enter the AES fused kernel.
#
# The fused kernel (gcm_fused) exists only on the VAES/AVX-512/GFNI tables and
# assumes AES round keys; feeding it an SM4 schedule produces garbage.  The
# guard is `!is_sm4 && ref.ops->gcm_fused != NULL`.  The soft backend has no
# gcm_fused slot, so the soft SM4 KAT (test_aead_gcm) and the kernel self-test
# (test_x86_backend) both stay green; only the mode-layer parity test that runs
# SM4-GCM on an accelerated backend sees it.  Added when test_aead_backend_parity
# gained the SM4 rows (SP6 AEAD audit).
# ---------------------------------------------------------------------------
mutate "gcm-sm4-fused-guard" src/aead/aead_gcm.c aead_backend_parity '
old = "                if (!is_sm4 && ref.ops->gcm_fused != NULL) {"
new = "                if (ref.ops->gcm_fused != NULL) {"
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new, 1)
'

echo
if [ "$ran" -eq 0 ]; then
    echo "RESULT: FAIL (no mutations ran -- build directory $BUILD has no test binaries)"
    exit 1
fi
if [ "$fails" -ne 0 ]; then
    echo "RESULT: FAIL ($fails mutation(s) not detected or not restored)"
    exit 1
fi
echo "RESULT: PASS ($ran mutations red, $ran restores green)"
exit 0

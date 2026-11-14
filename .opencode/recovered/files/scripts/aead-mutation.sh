



























































# Serialize the entire negative-control window.  The lock file lives in the
# build directory (an artifact location, not the source tree).  If the build
# directory is absent there is nothing to mutate and no lock is needed.
if [ -d "$BUILD" ]; then
    if ! command -v flock >/dev/null 2>&1; then
        echo "FATAL: flock not found; refusing to mutate without serialization" >&2
        exit 1
    fi
    LOCK="${AEAD_MUTATION_LOCK:-$BUILD/.aead-mutation.lock}"
    exec 9>"$LOCK" || exit 1
    flock 9 || exit 1
fi

fails=0
ran=0

# mutate <label> <file> <test-target> <python-statement>
#
# The python snippet receives the file path as sys.argv[1] and must perform the
# edit itself, exiting non-zero if its anchor is not unique.
mutate() {
    local label="$1" file="$2" target="$3" code="$4"
    local exe backup
    exe=$(find "$BUILD" -name "test_${target}" -type f | head -1)

    if [ -z "$exe" ] || [ ! -x "$exe" ]; then
        echo "SKIP $label: test binary test_${target} not built in $BUILD"
        return 0
    fi

    backup="$TMP/backup.$label"
    if ! cp "$file" "$backup"; then
        echo "MUTATION-SETUP-FAILED $label (cannot back up $file)"
        return 1
    fi
    ACTIVE_FILE="$file"
    ACTIVE_BACKUP="$backup"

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
        restore_active "mutation setup failed"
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

    restore_active
    if cmake --build "$BUILD" --target "test_${target}" >"$TMP/build2" 2>&1 \
       && "$exe" >"$TMP/out2" 2>&1; then
        echo "RESTORE $label: GREEN"
    else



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

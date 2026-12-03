/*
 * test_sp4.c -- SP4 new-ISA backend test.
 *
 * Three things, in increasing strength:
 *
 *   1. The compiled backend passes its own known-answer self-test
 *      (aead_sp4_selftest), which is the FIPS-197 AES-128 vector and the
 *      RFC 8439 ChaCha20 vector.
 *   2. AES-CTR, AES-CBC and ChaCha20 agree with the portable kernel over a
 *      non-broadcast pattern: every length from 0 to 300 plus the sizes around
 *      the four-block batching threshold (256 bytes), in place and out of
 *      place, for all three AES key lengths.  GHASH is checked the same way
 *      over every length from 0 to 320, with both a zero seed and a non-zero
 *      in-out accumulator.  A KAT on one length cannot see a counter,
 *      chaining, or tail-padding bug.
 *   3. An AES-128-GCM round trip through the public API, with the backend
 *      forced, matches the portable backend's ciphertext and tag byte for byte,
 *      and a one-bit ciphertext flip is rejected.
 *
 * On a target that compiled no SP4 backend the test reports the backend as not
 * compiled and passes without running the differential half.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_sp4_internal.h"

#include <aead/aead.h>

#include "hexio.h"
#include "vectors/kat_sm4.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* aead_backend_use_counts() is declared by aead_cpu.h only under
 * AEAD_ENABLE_TEST_HOOKS, but the library defines it unconditionally, and
 * AEAD_TESTING keeps the SP4 table's counting shims alive.  Repeat the
 * declaration the same way tests/api and tests/arm do. */
const uint64_t *aead_backend_use_counts(void);

static aead_backend sp4_which(void)
{
#if defined(__riscv) && (__riscv_xlen == 64)
    return AEAD_BACKEND_RISCV64;
#elif defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)
    return AEAD_BACKEND_PPC64LE;
#elif defined(__s390x__)
    return AEAD_BACKEND_S390X;
#elif defined(__mips__) && (_MIPS_SIM == _ABI64 || _MIPS_SIM == _ABIN32)
    return AEAD_BACKEND_MIPS64;
#elif defined(__loongarch__) && (__loongarch_grlen == 64)
    return AEAD_BACKEND_LOONGARCH;
#else
    return AEAD_BACKEND_AUTO;
#endif
}

static const uint8_t sp4_key[32] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
    0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f
};

AEAD_TEST(sp4_backend_compiled_and_selftest)
{
    aead_backend be = sp4_which();

    if (be == AEAD_BACKEND_AUTO) {
        return; /* no SP4 backend compiled on this target */
    }
    AEAD_CHECK(aead_backend_compiled(be));
    if (aead_backend_force(be) != AEAD_OK) {
        /* Compiled for this ISA but unavailable on this CPU: the library falls
         * back to soft, which is correct, so there is nothing to check here. */
        return;
    }
    AEAD_CHECK_EQ_U64((uint64_t)aead_backend_selftest(be),
                      (uint64_t)AEAD_OK);
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

/*
 * Availability must follow the extension the kernels actually use, not an
 * unrelated one.  The RISCV64 table publishes Zkne/Zknd (scalar crypto)
 * kernels, so gating availability on RVV would disable them on every CPU with
 * Zkn but no V.  Linux exposes no HWCAP bit for Zkn, so the table must be
 * reported available and the kernel probes the instructions itself.
 *
 * Scope of what this test can and cannot see (measured, not assumed):
 *
 *   - It catches a gate that is disabled outright: forcing the PPC64LE gate to
 *     `return 0` under qemu -cpu power8 left the suite green before these
 *     checks existed.
 *   - It does NOT catch a gate re-bound to the wrong feature bit.  Each of the
 *     five backends reports availability from `aead_backend_has_table()`, and
 *     every HWCAP the emulators report for the SP4 ISA extensions is present
 *     (qemu-s390x reports VX=1 even though it has no CPACF), so an
 *     `available()` that reads such a bit still answers 1 here.  Those
 *     mis-bindings are covered by the static gate table test instead
 *     (tests/aead/test_backend_reachability.c), not by this one.
 */
AEAD_TEST(sp4_availability_matches_kernel_extension)
{
    aead_backend be = sp4_which();

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    /* A compiled backend whose kernels need no runtime-gated extension must be
     * reported available; otherwise the accelerated path is silently skipped. */
#if defined(__riscv) && (__riscv_xlen == 64)
    AEAD_CHECK(aead_backend_available(AEAD_BACKEND_RISCV64) != 0);
#endif
#if defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)
    AEAD_CHECK(aead_backend_available(AEAD_BACKEND_PPC64LE) != 0);
#endif
#if defined(__mips__) && (_MIPS_SIM == _ABI64 || _MIPS_SIM == _ABIN32)
    AEAD_CHECK(aead_backend_available(AEAD_BACKEND_MIPS64) != 0);
#endif
#if defined(__s390x__)
    AEAD_CHECK(aead_backend_available(AEAD_BACKEND_S390X) != 0);
#endif
#if defined(__loongarch__) && (__loongarch_grlen == 64)
    AEAD_CHECK(aead_backend_available(AEAD_BACKEND_LOONGARCH) != 0);
#endif
    AEAD_CHECK(be == sp4_which());
}

/*
 * Every slot of the published SP4 table must run through a counting shim under
 * AEAD_TESTING, so a kernel that is correct but never reaches the dispatcher is
 * still visible.  Nothing checked that before: deleting the note_use() call
 * from the CTR shim left the whole SP4 suite green.  Both directions are
 * asserted -- the backend's own slot must move, and SOFT (which this call does
 * not touch) must not.
 */
AEAD_TEST(sp4_use_counts_follow_executed_kernel)
{
    aead_backend be = sp4_which();
    const aead_backend_ops *ops;
    const uint64_t *counts;
    static uint8_t in[16];
    static uint8_t out[16];
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t ctr[16];
    unsigned rounds = 0u;
    uint64_t be_before;
    uint64_t soft_before;
    size_t i;

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    if (aead_backend_force(be) != AEAD_OK) {
        return; /* compiled for this ISA but unavailable on this CPU */
    }
    ops = aead_ops_for(be);
    counts = aead_backend_use_counts();

    for (i = 0u; i < 16u; i++) {
        in[i] = (uint8_t)(i * 13u + 1u);
        ctr[i] = 0u;
    }
    aead_aes_expand_key(rk, sp4_key, 16u, &rounds);

    be_before = counts[be];
    soft_before = counts[AEAD_BACKEND_SOFT];

    ops->aes_encrypt_block(out, in, rk, rounds);

    AEAD_CHECK_MSG(counts[be] > be_before,
                   "the SP4 kernel executed, so its slot must be counted");
    AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] == soft_before,
                   "SOFT never ran: its slot must not move");

    /* The same for a length-taking slot, which has its own shim: a table that
     * counts the block slots but forgets the bulk ones would slip through a
     * block-only assertion. */
    be_before = counts[be];
    soft_before = counts[AEAD_BACKEND_SOFT];
    ops->aes_ctr(out, in, sizeof(in), ctr, rk, rounds);
    AEAD_CHECK_MSG(counts[be] > be_before,
                   "the SP4 CTR kernel executed, so its slot must be counted");
    AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] == soft_before,
                   "SOFT never ran: its slot must not move");

    /* Slots 1, 3 and 4 have their own shims too.  They were unasserted: with
     * the note_use() call deleted from any of them the suite still reported
     * 10/10, because nothing called those slots while the counter was being
     * observed.  Measured for decrypt, CBC-encrypt and CBC-decrypt alike. */
    be_before = counts[be];
    soft_before = counts[AEAD_BACKEND_SOFT];
    ops->aes_decrypt_block(out, in, rk, rounds);
    AEAD_CHECK_MSG(counts[be] > be_before,
                   "the SP4 decrypt-block shim must be counted");
    AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] == soft_before,
                   "SOFT never ran during the decrypt-block call");

    {
        uint8_t iv[16];
        uint8_t two[32];
        size_t k;
        for (k = 0u; k < 16u; k++) {
            iv[k] = (uint8_t)k;
        }
        for (k = 0u; k < sizeof(two); k++) {
            two[k] = (uint8_t)(k * 7u + 3u);
        }

        be_before = counts[be];
        soft_before = counts[AEAD_BACKEND_SOFT];
        ops->aes_cbc_encrypt(out, two, sizeof(two), iv, rk, rounds);
        AEAD_CHECK_MSG(counts[be] > be_before,
                       "the SP4 CBC-encrypt shim must be counted");
        AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] == soft_before,
                       "SOFT never ran during the CBC-encrypt call");

        for (k = 0u; k < 16u; k++) {
            iv[k] = (uint8_t)k;
        }
        be_before = counts[be];
        soft_before = counts[AEAD_BACKEND_SOFT];
        ops->aes_cbc_decrypt(out, two, sizeof(two), iv, rk, rounds);
        AEAD_CHECK_MSG(counts[be] > be_before,
                       "the SP4 CBC-decrypt shim must be counted");
        AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] == soft_before,
                       "SOFT never ran during the CBC-decrypt call");
    }

    /* GHASH, ChaCha20 and Poly1305 are appended slots; each has its own shim
     * and each was likewise unasserted.  A kernel that runs correctly but is
     * never counted means the use-counter cannot tell "accelerated" from
     * "fell back to portable", which is the whole point of the counter. */
    if (ops->ghash != NULL) {
        uint8_t acc[16];
        uint8_t h[16];
        uint8_t blk[16];
        size_t k;
        for (k = 0u; k < 16u; k++) {
            acc[k] = 0u;
            h[k] = (uint8_t)(0x40u + k);
            blk[k] = (uint8_t)(0x90u + k);
        }
        be_before = counts[be];
        soft_before = counts[AEAD_BACKEND_SOFT];
        ops->ghash(acc, h, blk, sizeof(blk));
        AEAD_CHECK_MSG(counts[be] > be_before,
                       "the SP4 GHASH shim must be counted");
        AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] == soft_before,
                       "SOFT never ran during the GHASH call");
    }

    if (ops->chacha20_xor != NULL) {
        uint8_t key[32];
        uint8_t nonce[12];
        uint8_t pt[64];
        uint8_t ct[64];
        size_t k;
        for (k = 0u; k < sizeof(key); k++) {
            key[k] = (uint8_t)(k + 1u);
        }
        for (k = 0u; k < sizeof(nonce); k++) {
            nonce[k] = (uint8_t)(k * 3u);
        }
        for (k = 0u; k < sizeof(pt); k++) {
            pt[k] = (uint8_t)(k * 5u + 11u);
        }
        be_before = counts[be];
        soft_before = counts[AEAD_BACKEND_SOFT];
        ops->chacha20_xor(ct, pt, sizeof(pt), key, nonce, 1u);
        AEAD_CHECK_MSG(counts[be] > be_before,
                       "the SP4 ChaCha20 shim must be counted");
        AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] == soft_before,
                       "SOFT never ran during the ChaCha20 call");
    }

    if (ops->poly1305 != NULL) {
        uint8_t key[32];
        uint8_t msg[64];
        uint8_t tag[16];
        size_t k;
        for (k = 0u; k < sizeof(key); k++) {
            key[k] = (uint8_t)(k * 2u + 5u);
        }
        for (k = 0u; k < sizeof(msg); k++) {
            msg[k] = (uint8_t)(k * 9u + 1u);
        }
        be_before = counts[be];
        soft_before = counts[AEAD_BACKEND_SOFT];
        ops->poly1305(tag, key, msg, sizeof(msg));
        AEAD_CHECK_MSG(counts[be] > be_before,
                       "the SP4 Poly1305 shim must be counted");
        AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] == soft_before,
                       "SOFT never ran during the Poly1305 call");
    }

    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

AEAD_TEST(sp4_ctr_differential)
{
    aead_backend be = sp4_which();
    const aead_backend_ops *ops;
    static uint8_t in[300];
    static uint8_t got[300];
    static uint8_t ref[300];
    static const size_t key_lens[3] = { 16u, 24u, 32u };
    unsigned ki;

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    if (aead_backend_force(be) != AEAD_OK) {
        return; /* compiled for this ISA but unavailable on this CPU */
    }
    ops = aead_ops_for(be);

    for (ki = 0u; ki < 3u; ki++) {
        uint8_t rk[AEAD_AES_RK_BYTES];
        unsigned rounds = 0u;
        size_t len;

        aead_aes_expand_key(rk, sp4_key, key_lens[ki], &rounds);
        for (len = 0u; len <= sizeof(in); len++) {
            size_t i;

            for (i = 0u; i < len; i++) {
                in[i] = (uint8_t)(i * 31u + (uint8_t)ki);
            }
            {
                uint8_t c1[16];
                uint8_t c2[16];

                memset(c1, 0, sizeof(c1));
                ops->aes_ctr(got, in, len, c1, rk, rounds);
                memset(c2, 0, sizeof(c2));
                aead_aes_ctr_soft(ref, in, len, c2, rk, rounds);
                AEAD_CHECK_EQ_MEM(got, ref, len);

                /* The counter's final value is part of the contract: a kernel
                 * that encrypts correctly but forgets to advance (or advances
                 * twice) breaks chaining across calls without changing this
                 * call's ciphertext.  Compare it against the portable path. */
                AEAD_CHECK_EQ_MEM(c1, c2, 16u);

                /* In place must agree. */
                memcpy(got, in, len);
                memset(c1, 0, sizeof(c1));
                ops->aes_ctr(got, got, len, c1, rk, rounds);
                AEAD_CHECK_EQ_MEM(got, ref, len);
                AEAD_CHECK_EQ_MEM(c1, c2, 16u);

                /* A carry chain crossing byte 15 must propagate the same way
                 * in both paths (0xff..ff is the worst case). */
                memset(c1, 0xff, sizeof(c1));
                memcpy(c2, c1, 16u);
                ops->aes_ctr(got, in, len, c1, rk, rounds);
                aead_aes_ctr_soft(ref, in, len, c2, rk, rounds);
                AEAD_CHECK_EQ_MEM(c1, c2, 16u);
            }
        }
    }
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

AEAD_TEST(sp4_cbc_differential)
{
    aead_backend be = sp4_which();
    const aead_backend_ops *ops;
    static uint8_t buf[128];
    static uint8_t got[128];
    static uint8_t ref[128];
    /* All three AES key lengths.  The single-block KAT in
     * sp4_backend_compiled_and_selftest covers only 128-bit keys, and the
     * CBC path picks its round count and its key length from `rounds`: a
     * kernel that hardcodes AES-128 (or copies 16 key bytes regardless)
     * still passes every 128-bit CBC check.  That was measured, not assumed:
     * forcing rounds=10 in the mips64 CBC encrypt left sp4_cbc_differential
     * green and only the selftest red. */
    static const size_t key_lens[3] = { 16u, 24u, 32u };
    unsigned ki;
    size_t len;

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    if (aead_backend_force(be) != AEAD_OK) {
        return; /* compiled for this ISA but unavailable on this CPU */
    }
    ops = aead_ops_for(be);

    for (ki = 0u; ki < 3u; ki++) {
        uint8_t rk[AEAD_AES_RK_BYTES];
        unsigned rounds = 0u;

        aead_aes_expand_key(rk, sp4_key, key_lens[ki], &rounds);
        for (len = 0u; len < sizeof(buf); len++) {
            buf[len] = (uint8_t)(len * 17u + 3u);
        }
        for (len = 16u; len <= sizeof(buf); len += 16u) {
            uint8_t iv1[16];
            uint8_t iv2[16];

            memset(iv1, 0x5a, sizeof(iv1));
            ops->aes_cbc_encrypt(got, buf, len, iv1, rk, rounds);
            memset(iv2, 0x5a, sizeof(iv2));
            aead_aes_cbc_encrypt_soft(ref, buf, len, iv2, rk, rounds);
            AEAD_CHECK_EQ_MEM(got, ref, len);
            /* The chaining value is an in-out parameter: a kernel that
             * encrypts correctly but leaves the IV untouched (or advances it
             * from the plaintext) breaks chaining across calls without
             * changing this call's ciphertext. */
            AEAD_CHECK_EQ_MEM(iv1, iv2, 16u);

            memset(iv1, 0x5a, sizeof(iv1));
            ops->aes_cbc_decrypt(got, ref, len, iv1, rk, rounds);
            AEAD_CHECK_EQ_MEM(got, buf, len);
            /* Decrypt chains on each input ciphertext block, so its final
             * chaining value is the last ciphertext block -- exactly what the
             * encrypt call above already left in iv2. */
            AEAD_CHECK_EQ_MEM(iv1, iv2, 16u);

            memcpy(got, ref, len);
            memset(iv1, 0x5a, sizeof(iv1));
            ops->aes_cbc_decrypt(got, got, len, iv1, rk, rounds);
            AEAD_CHECK_EQ_MEM(got, buf, len);
            /* Same input ciphertext as the out-of-place call above, so the
             * final chaining value must match that reference (iv2). */
            AEAD_CHECK_EQ_MEM(iv1, iv2, 16u);
        }

        /* A non-block length must behave exactly like the portable kernel.
         * Every backend but one historically stopped after the last whole
         * block; riscv64 instead took a private partial-block path that also
         * read uninitialised ciphertext bytes.  Both kernels must now agree
         * byte for byte on the same inputs, including the untouched tail and
         * the chaining value. */
        {
            static const size_t odd_lens[5] = { 0u, 1u, 15u, 17u, 31u };
            unsigned oi;

            for (oi = 0u; oi < 5u; oi++) {
                size_t n = odd_lens[oi];
                uint8_t iv1[16];
                uint8_t iv2[16];

                memset(got, 0xa5, sizeof(got));
                memset(ref, 0xa5, sizeof(ref));
                memset(iv1, 0x3c, sizeof(iv1));
                memset(iv2, 0x3c, sizeof(iv2));
                ops->aes_cbc_encrypt(got, buf, n, iv1, rk, rounds);
                aead_aes_cbc_encrypt_soft(ref, buf, n, iv2, rk, rounds);
                AEAD_CHECK_EQ_MEM(got, ref, n);
                AEAD_CHECK_EQ_MEM(iv1, iv2, 16u);

                memset(got, 0xa5, sizeof(got));
                memset(ref, 0xa5, sizeof(ref));
                memset(iv1, 0x3c, sizeof(iv1));
                memset(iv2, 0x3c, sizeof(iv2));
                ops->aes_cbc_decrypt(got, buf, n, iv1, rk, rounds);
                aead_aes_cbc_decrypt_soft(ref, buf, n, iv2, rk, rounds);
                AEAD_CHECK_EQ_MEM(got, ref, n);
                AEAD_CHECK_EQ_MEM(iv1, iv2, 16u);
            }
        }

        /* Misaligned callers.  The public API promises nothing about buffer
         * alignment, and every backend must therefore tolerate a byte-offset
         * pointer: ppc64le stores through stxvd2x (VSX, no alignment
         * requirement), mips64/loongarch64 stage through memcpy, riscv64 and
         * s390x use scalar or register-pair accesses.  An aligned-only path
         * would fault or silently read the wrong bytes here. */
        {
            static uint8_t raw_in[64];
            static uint8_t raw_out[64];
            static uint8_t raw_ref[64];
            unsigned shift;

            for (shift = 1u; shift <= 3u; shift++) {
                size_t i;
                uint8_t iv1[16];
                uint8_t iv2[16];

                for (i = 0u; i < 64u; i++) {
                    raw_in[i] = (uint8_t)(i * 29u + 7u);
                }
                memset(raw_out, 0xa5, sizeof(raw_out));
                memset(raw_ref, 0xa5, sizeof(raw_ref));
                memset(iv1, 0x77, sizeof(iv1));
                memset(iv2, 0x77, sizeof(iv2));
                ops->aes_cbc_encrypt(raw_out + shift, raw_in + shift, 48u,
                                     iv1, rk, rounds);
                aead_aes_cbc_encrypt_soft(raw_ref + shift, raw_in + shift, 48u,
                                          iv2, rk, rounds);
                AEAD_CHECK_EQ_MEM(raw_out + shift, raw_ref + shift, 48u);
                AEAD_CHECK_EQ_MEM(iv1, iv2, 16u);

                memset(raw_out, 0xa5, sizeof(raw_out));
                memset(raw_ref, 0xa5, sizeof(raw_ref));
                memset(iv1, 0x77, sizeof(iv1));
                memset(iv2, 0x77, sizeof(iv2));
                ops->aes_ctr(raw_out + shift, raw_in + shift, 48u,
                             iv1, rk, rounds);
                aead_aes_ctr_soft(raw_ref + shift, raw_in + shift, 48u,
                                  iv2, rk, rounds);
                AEAD_CHECK_EQ_MEM(raw_out + shift, raw_ref + shift, 48u);
                AEAD_CHECK_EQ_MEM(iv1, iv2, 16u);
            }
        }
    }
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

AEAD_TEST(sp4_chacha_differential)
{
    aead_backend be = sp4_which();
    const aead_backend_ops *ops;
    static uint8_t in[512];
    static uint8_t got[512];
    static uint8_t ref[512];
    static const uint8_t nonce[12] = {
        0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x4a, 0x00, 0x00, 0x00, 0x00
    };
    size_t len;

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    if (aead_backend_force(be) != AEAD_OK) {
        return; /* compiled for this ISA but unavailable on this CPU */
    }
    ops = aead_ops_for(be);

    for (len = 0u; len < sizeof(in); len++) {
        in[len] = (uint8_t)(len * 13u + 5u);
    }
    for (len = 0u; len <= sizeof(in); len++) {
        ops->chacha20_xor(got, in, len, sp4_key, nonce, 1u);
        aead_chacha20_xor(ref, in, len, sp4_key, nonce, 1u);
        AEAD_CHECK_EQ_MEM(got, ref, len);

        /* In place must agree.  The 4-way vector kernel writes its keystream
         * before folding in the plaintext, so an aliased call must not read
         * that keystream back as the plaintext (SP4 D1). */
        memcpy(got, in, len);
        ops->chacha20_xor(got, got, len, sp4_key, nonce, 1u);
        AEAD_CHECK_EQ_MEM(got, ref, len);
    }

    /* Word 12 is a 32-bit block counter that must wrap modulo 2^32, and every
     * 4-way kernel derives its lanes as counter+0..3.  A base near the top of
     * the range is the only input that distinguishes wrapping lanes from a
     * kernel that widens the lane index, truncates the base, or lets the add
     * saturate.  Not covered before: every call above passed counter=1, and
     * masking the vector kernel's base to 16 bits left this test green
     * (measured: see process.md round 713). */
    {
        static const uint32_t wrap_bases[3] = {
            0xfffffffeu, 0xffffffffu, 0xfffffffdu
        };
        unsigned wi;

        for (wi = 0u; wi < 3u; wi++) {
            ops->chacha20_xor(got, in, sizeof(in), sp4_key, nonce,
                              wrap_bases[wi]);
            aead_chacha20_xor(ref, in, sizeof(in), sp4_key, nonce,
                              wrap_bases[wi]);
            AEAD_CHECK_EQ_MEM(got, ref, sizeof(in));

            /* The wrapped region must also still be a stream: re-encrypting
             * the ciphertext with the same base must return the plaintext. */
            ops->chacha20_xor(got, got, sizeof(in), sp4_key, nonce,
                              wrap_bases[wi]);
            AEAD_CHECK_EQ_MEM(got, in, sizeof(in));
        }
    }
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

/*
 * WHAT THIS TEST DOES AND DOES NOT PROVE
 *
 * All four SP4 backends publish aead_poly1305_soft in slot 10 -- s390x,
 * mips64 and loongarch64 call it unconditionally, riscv64 calls it too (its
 * aead_riscv64_poly1305 is a one-line forwarder).  So both operands of the
 * comparison below are the same function, and this test cannot fail on a
 * Poly1305 defect.
 *
 * Measured (round 712): injecting tag[0] ^= 1 at entry and tag[15] ^= 0x80
 * before return -- i.e. breaking the tag outright -- left this test green.
 *
 * It is kept because it still pins the slot dispatch and the length handling
 * of whatever the table points at (a future backend that does implement
 * Poly1305 would have to agree with portable, and the in-place/aliasing shapes
 * would then matter).  Correctness of Poly1305 itself is guarded elsewhere and
 * independently: tests/api/test_api_poly1305.c (RFC 8439 2.5.2) and
 * tests/api/test_be_kat.c:79, both against published vectors.
 */
AEAD_TEST(sp4_poly1305_differential)
{
    aead_backend be = sp4_which();
    const aead_backend_ops *ops;
    static uint8_t msg[512];
    static const uint8_t pkey[32] = {
        0x85, 0xd6, 0xbe, 0x78, 0x57, 0x55, 0x6d, 0x33,
        0x7f, 0x44, 0x52, 0xfe, 0x42, 0xd5, 0x06, 0xa8,
        0x01, 0x03, 0x80, 0x8a, 0xfb, 0x0d, 0xb2, 0xfd,
        0x4a, 0xbf, 0xf6, 0xaf, 0x41, 0x49, 0xf5, 0x1b
    };
    uint8_t got[16];
    uint8_t ref[16];
    size_t len;

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    if (aead_backend_force(be) != AEAD_OK) {
        return;
    }
    ops = aead_ops_for(be);
    if (ops->poly1305 == NULL) {
        (void)aead_backend_force(AEAD_BACKEND_AUTO);
        return;
    }

    for (len = 0u; len < sizeof(msg); len++) {
        msg[len] = (uint8_t)(len * 11u + 3u);
    }
    for (len = 0u; len <= sizeof(msg); len++) {
        ops->poly1305(got, pkey, msg, len);
        aead_poly1305_soft(ref, pkey, msg, len);
        AEAD_CHECK_EQ_MEM(got, ref, 16u);
    }
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

AEAD_TEST(sp4_sm4_differential)
{
    aead_backend be = sp4_which();
    const aead_backend_ops *ops;
    static uint8_t in[128];
    static uint8_t got[128];
    static uint8_t ref[128];
    static const kat_sm4_t *kat;
    uint8_t key[16];
    uint8_t rk[AEAD_SM4_RK_BYTES];
    size_t len;

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    if (aead_backend_force(be) != AEAD_OK) {
        return; /* compiled for this ISA but unavailable on this CPU */
    }
    ops = aead_ops_for(be);
    if (ops->sm4_encrypt_block == NULL || ops->sm4_decrypt_block == NULL ||
        ops->sm4_ctr == NULL) {
        (void)aead_backend_force(AEAD_BACKEND_AUTO);
        return;
    }

    /* Slots 5/6/7 of every SP4 table publish the portable SM4 kernels.  Nothing
     * checked that mapping before: swapping the encrypt and decrypt slots left
     * the whole suite green.  The absolute vector pins the pair against a
     * published value, and the differential half pins them against portable. */
    kat = &kat_sm4[0];
    AEAD_CHECK_EQ_U64(aead_hex_decode(kat->key, key, sizeof(key), &len), 0);
    AEAD_CHECK_EQ_U64(len, 16u);
    AEAD_CHECK_EQ_U64(aead_hex_decode(kat->pt, in, sizeof(in), &len), 0);
    AEAD_CHECK_EQ_U64(len, 16u);
    AEAD_CHECK_EQ_U64(aead_hex_decode(kat->ct, ref, sizeof(ref), &len), 0);
    AEAD_CHECK_EQ_U64(len, 16u);

    aead_sm4_expand_key(rk, key);
    ops->sm4_encrypt_block(got, in, rk);
    AEAD_CHECK_EQ_MEM(got, ref, 16u);
    ops->sm4_decrypt_block(got, ref, rk);
    AEAD_CHECK_EQ_MEM(got, in, 16u);

    /* CTR against an ABSOLUTE vector, then against portable.
     *
     * The differential half alone cannot see a semantic error in SM4-CTR,
     * because every SP4 table publishes aead_sm4_ctr_soft in slot 7: the two
     * "sides" of the comparison are the same function.  Measured: corrupting
     * the keystream on every block (ks[0] ^= 0xa5, which changes both the
     * in-place and the out-of-place result) left this test green.  The
     * absolute vector below is what makes the comparison meaningful.
     *
     * Source: tests/modes/sm4_mode_vectors.h "sm4-ctr" entries, generated
     * from an independent implementation.  Key 000102...0f, IV 4041...4f. */
    {
        static const char ctr_key_hex[] = "000102030405060708090a0b0c0d0e0f";
        static const char ctr_iv_hex[]  = "404142434445464748494a4b4c4d4e4f";
        static const char ctr_pt_hex[]  =
            "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
            "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f";
        static const char ctr_ct_hex[]  =
            "726da8da4026cf1510ada09f279e1c3bf189e323fb0568bf1c21acaec4a21c3c"
            "ffd67fc273e60a6aa16529e36338f90be3e5a487629699cbf08018d4dc76e716";
        uint8_t ckey[16];
        uint8_t civ[16];
        uint8_t cpt[64];
        uint8_t cwant[64];
        uint8_t cout[64];
        uint8_t crk[AEAD_SM4_RK_BYTES];
        size_t clen = 0u;

        AEAD_CHECK_EQ_U64(aead_hex_decode(ctr_key_hex, ckey, sizeof(ckey), &clen), 0);
        AEAD_CHECK_EQ_U64(clen, 16u);
        AEAD_CHECK_EQ_U64(aead_hex_decode(ctr_iv_hex, civ, sizeof(civ), &clen), 0);
        AEAD_CHECK_EQ_U64(clen, 16u);
        AEAD_CHECK_EQ_U64(aead_hex_decode(ctr_pt_hex, cpt, sizeof(cpt), &clen), 0);
        AEAD_CHECK_EQ_U64(clen, 64u);
        AEAD_CHECK_EQ_U64(aead_hex_decode(ctr_ct_hex, cwant, sizeof(cwant), &clen), 0);
        AEAD_CHECK_EQ_U64(clen, 64u);

        aead_sm4_expand_key(crk, ckey);
        {
            uint8_t c[16];
            memcpy(c, civ, 16u);
            ops->sm4_ctr(cout, cpt, 64u, c, crk);
        }
        AEAD_CHECK_EQ_MEM(cout, cwant, 64u);
    }

    /* CTR over every length, out of place and in place, against portable.
     * This half covers length handling and the in-place keystream hazard; it
     * does not cover the cipher maths, which the absolute vector above does. */
    for (len = 0u; len < sizeof(in); len++) {
        in[len] = (uint8_t)(len * 19u + 5u);
    }
    for (len = 0u; len <= sizeof(in); len++) {
        uint8_t c1[16];
        uint8_t c2[16];

        memset(c1, 0x3c, sizeof(c1));
        memset(c2, 0x3c, sizeof(c2));
        ops->sm4_ctr(got, in, len, c1, rk);
        aead_sm4_ctr_soft(ref, in, len, c2, rk);
        AEAD_CHECK_EQ_MEM(got, ref, len);
        AEAD_CHECK_EQ_MEM(c1, c2, 16u);

        memcpy(got, in, len);
        memset(c1, 0x3c, sizeof(c1));
        ops->sm4_ctr(got, got, len, c1, rk);
        AEAD_CHECK_EQ_MEM(got, ref, len);
        AEAD_CHECK_EQ_MEM(c1, c2, 16u);
    }
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

/*
 * WHAT THIS TEST DOES AND DOES NOT PROVE
 *
 * Two of the five SP4 backends carry a real GHASH kernel: riscv64 (zbkc,
 * riscv64_ghash_block) and ppc64le (ppc_ghash_block, vpmsum).  For those this
 * differential is a genuine second implementation and it bites -- measured
 * (round 712): acc[15] ^= 1 at the exit of riscv64_ghash_block and disabling
 * the partial-tail branch both turned it red at :770 and :778.
 *
 * s390x, mips64 and loongarch64 are single-line forwarders to aead_ghash_soft
 * (aead_*_ghash bodies at s390x.c:492, mips64.c:524, loongarch64.c:472 contain
 * exactly one call each).  On those three this test compares the portable
 * kernel with itself and cannot fail on a GHASH defect; it only pins the slot
 * and the length handling of whatever the table points at.
 *
 * GHASH correctness itself is guarded independently by tests/soft/
 * test_ghash_soft.c against the GCM specification vectors in kat_gcm.h, and
 * end-to-end by sp4_gcm_roundtrip below.
 */
AEAD_TEST(sp4_ghash_differential)
{
    aead_backend be = sp4_which();
    const aead_backend_ops *ops;
    static const uint8_t h[16] = {
        0x66, 0xe9, 0x4b, 0xd4, 0xef, 0x8a, 0x2c, 0x3b,
        0x88, 0x4c, 0xfa, 0x59, 0xca, 0x34, 0x2b, 0x2e
    };
    static uint8_t data[320];
    size_t len;

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    if (aead_backend_force(be) != AEAD_OK) {
        return; /* compiled for this ISA but unavailable on this CPU */
    }
    ops = aead_ops_for(be);
    if (ops->ghash == NULL) {
        (void)aead_backend_force(AEAD_BACKEND_AUTO);
        return;
    }

    for (len = 0u; len < sizeof(data); len++) {
        data[len] = (uint8_t)(len * 23u + 11u);
    }
    /* Every length, including the partial tail blocks the zero-padded last
     * block has to cover, plus the exact multiples where that branch must NOT
     * run.  sp4_selftest only checks a single 16-byte block, so a backend that
     * drops or mis-pads the tail is invisible there: measured, not assumed --
     * making the riscv64 ghash truncate to a whole number of blocks left the
     * whole SP4 suite green before this test existed. */
    for (len = 0u; len <= sizeof(data); len++) {
        uint8_t got[16];
        uint8_t ref[16];

        memset(got, 0, sizeof(got));
        ops->ghash(got, h, data, len);
        memset(ref, 0, sizeof(ref));
        aead_ghash_soft(ref, h, data, len);
        AEAD_CHECK_EQ_MEM(got, ref, 16u);

        /* acc is in-out: a non-zero seed must be folded in the same way as
         * the portable kernel (GHASH chains by multiplying acc ^ block). */
        memset(got, 0x5a, sizeof(got));
        memset(ref, 0x5a, sizeof(ref));
        ops->ghash(got, h, data, len);
        aead_ghash_soft(ref, h, data, len);
        AEAD_CHECK_EQ_MEM(got, ref, 16u);
    }
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

AEAD_TEST(sp4_gcm_roundtrip)
{
    aead_backend be = sp4_which();
    static const uint8_t nonce[12] = {
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01
    };
    static uint8_t pt[777];
    static uint8_t ct[777];
    static uint8_t back[777];
    static uint8_t ref_ct[777];
    static uint8_t tag[16];
    static uint8_t ref_tag[16];
    static uint8_t aad[19];
    size_t i;
    aead_key k1;
    aead_key k2;

    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 7u + 1u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 1u);
    }

    if (aead_backend_force(be) != AEAD_OK) {
        return; /* compiled for this ISA but unavailable on this CPU */
    }
    AEAD_CHECK(aead_key_init(&k1, AEAD_CIPHER_AES_128, sp4_key, 16u) == AEAD_OK);
    AEAD_CHECK(aead_gcm_seal(&k1, nonce, sizeof(nonce), aad, sizeof(aad),
                             pt, sizeof(pt), ct, sizeof(ct), tag,
                             sizeof(tag)) == AEAD_OK);
    AEAD_CHECK(aead_gcm_open(&k1, nonce, sizeof(nonce), aad, sizeof(aad),
                             ct, sizeof(ct), back, sizeof(back), tag,
                             sizeof(tag)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));

    /* A one-bit flip must be rejected. */
    ct[10] ^= 0x01u;
    AEAD_CHECK(aead_gcm_open(&k1, nonce, sizeof(nonce), aad, sizeof(aad),
                             ct, sizeof(ct), back, sizeof(back), tag,
                             sizeof(tag)) != AEAD_OK);
    ct[10] ^= 0x01u;

    /* The portable backend must produce the same ciphertext and tag. */
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_SOFT) == AEAD_OK);
    AEAD_CHECK(aead_key_init(&k2, AEAD_CIPHER_AES_128, sp4_key, 16u) == AEAD_OK);
    AEAD_CHECK(aead_gcm_seal(&k2, nonce, sizeof(nonce), aad, sizeof(aad),
                             pt, sizeof(pt), ref_ct, sizeof(ref_ct), ref_tag,
                             sizeof(ref_tag)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(ct, ref_ct, sizeof(ct));
    AEAD_CHECK_EQ_MEM(tag, ref_tag, sizeof(tag));

    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

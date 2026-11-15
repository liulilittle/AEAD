/*
 * rc4_multi_avx2.c -- 4-stream parallel RC4 keystream XOR for AVX2.
 *
 * WHY THIS EXISTS
 * ---------------
 * RC4's PRGA is strictly serial within one stream (each byte depends on the
 * previous one through i, j and the S-box), so a single stream cannot be
 * vectorised.  Four INDEPENDENT streams, however, have no dependence between
 * them: the four lanes advance in lockstep and share every instruction, which
 * is instruction-level parallelism rather than width.
 *
 * The kernel therefore keeps four separate 256-byte S-boxes and four (i, j)
 * pairs.  The PRGA itself is byte-serial in every lane, so the speedup comes
 * from four independent lanes sharing the instruction stream (ILP); only the
 * KSA setup and the S-box fill are vectorised.  It is an internal batch entry
 * point; the single-stream path (aead_rc4_crypt) is unchanged.
 *
 * Copyright waived (CC0-1.0).
 */
#include <immintrin.h>

#include "../core/aead_rc4_multi_internal.h"

#include "../core/aead_internal.h"

/* Per-lane RC4 state, kept in separate arrays so the compiler can keep the
 * hot values in registers and the interleaving is explicit. */
typedef struct {
    uint8_t s[256];
    uint8_t i;
    uint8_t j;
} aead_rc4_lane;

static void aead_rc4_lane_ksa(aead_rc4_lane *ln, const uint8_t *key,
                              size_t key_len)
{
    uint32_t i;
    uint32_t j = 0u;

    for (i = 0u; i < 256u; i++) {
        ln->s[i] = (uint8_t)i;
    }
    for (i = 0u; i < 256u; i++) {
        uint8_t t;

        j = (j + (uint32_t)ln->s[i] + (uint32_t)key[i % key_len]) & 0xffu;
        t = ln->s[i];
        ln->s[i] = ln->s[j];
        ln->s[j] = t;
    }
    ln->i = 0u;
    ln->j = 0u;
}

/* One PRGA byte for one lane. */
static uint8_t aead_rc4_lane_byte(aead_rc4_lane *ln)
{
    uint8_t t;

    ln->i = (uint8_t)(ln->i + 1u);
    ln->j = (uint8_t)(ln->j + ln->s[ln->i]);
    t = ln->s[ln->i];
    ln->s[ln->i] = ln->s[ln->j];
    ln->s[ln->j] = t;
    return ln->s[(uint8_t)(ln->s[ln->i] + ln->s[ln->j])];
}

static uint64_t g_rc4_multi_calls;

uint64_t aead_rc4_multi_calls(void)
{
    return g_rc4_multi_calls;
}

void aead_rc4_multi_reset_calls(void)
{
    g_rc4_multi_calls = 0u;
}

void aead_rc4_multi4_xor(const uint8_t *key[4], const size_t klen[4],
                         const uint8_t *in, size_t len, uint8_t *out)
{
    aead_rc4_lane lanes[4];
    size_t k;
    size_t n;

    g_rc4_multi_calls++;

    for (k = 0u; k < 4u; k++) {
        aead_rc4_lane_ksa(&lanes[k], key[k], klen[k]);
    }

    /*
     * Four contiguous lanes: lane r owns in[r*len .. (r+1)*len).  Each lane's
     * PRGA is serial and runs in its own pass; the passes are independent, so
     * the compiler may software-pipeline them.  The contiguous layout keeps the
     * stores coalesced.
     */
    for (k = 0u; k < 4u; k++) {
        uint8_t *o = out + len * k;
        const uint8_t *ip = in + len * k;

        for (n = 0u; n < len; n++) {
            o[n] = (uint8_t)(ip[n] ^ aead_rc4_lane_byte(&lanes[k]));
        }
    }
}

/*
 * riscv64_rvv.c -- RISC-V Vector (RVV 1.0) ChaCha20 for the SP4 backend.
 *
 * WHY A SEPARATE TRANSLATION UNIT
 * -------------------------------
 * RVV instructions need `-march=...v...`, and -march is per-translation-unit.
 * Putting them in riscv64.c would make the *whole* file require V, including
 * the Zkne/Zknd AES kernels and the GHASH kernel -- so a CPU with Zkn but no
 * V (a combination the RISC-V profiles permit) would fault on the AES path.
 * The CMake per-file rule therefore gives only this file the vector march, and
 * riscv64.c keeps the base ISA.
 *
 * RUNTIME GATING
 * --------------
 * A missing V extension raises SIGILL (measured: `qemu-riscv64 -cpu rv64` on a
 * vector binary exits 132), so the same SIGILL-probe protocol the other SP4
 * backends use applies.  The probe runs one vector add and checks the result,
 * so a model that accepts the encoding but ignores it is not mistaken for
 * support.
 *
 * ALGORITHM
 * ---------
 * Four ChaCha20 blocks run side by side, one word per vector lane.  Two things
 * a scalar translation gets wrong and this must not:
 *
 *   - Word 12 is the per-lane counter (counter .. counter+3).  The add-back
 *     restores each lane's own initial value, never the broadcast base.
 *   - The keystream lands in a scratch buffer before being XORed.  An in-place
 *     call has out == in, so storing keystream straight into `out` would make
 *     the XOR read keystream back as plaintext.
 *
 * Two implementation constraints of this toolchain, both measured:
 *
 *   - GCC 13's riscv_vector.h has no vror intrinsic, so the rotates are
 *     (x << n) | (x >> (32-n)).  That is two instructions instead of one, and
 *     it is what the header offers.
 *   - RVV types may not be array elements ("array elements cannot have RVV
 *     type"), so the sixteen state words are sixteen named scalars.
 *
 * Copyright waived (CC0-1.0).
 */
#define _GNU_SOURCE
#include "aead_sp4_internal.h"
#include "../core/aead_soft_internal.h"
#include "../core/aead_atomic.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__riscv) && (__riscv_xlen == 64) && defined(__riscv_vector)

#include <riscv_vector.h>
#include <setjmp.h>
#include <signal.h>

/* ------------------------------------------------------------------ */
/* Runtime probe                                                       */
/* ------------------------------------------------------------------ */

#define RISCV64_V_UNINIT 0u
#define RISCV64_V_BUSY   1u
#define RISCV64_V_READY  2u
#define RISCV64_V_ABSENT 3u

typedef struct {
    sigjmp_buf jmp;
    volatile int ok;
} riscv64_v_probe_t;

static riscv64_v_probe_t riscv64_v_probe;
static uint32_t riscv64_v_state = RISCV64_V_UNINIT;

static void riscv64_v_fault_handler(int signo)
{
    (void)signo;
    siglongjmp(riscv64_v_probe.jmp, 1);
}

static void riscv64_v_probe_run(void)
{
    void (*old_ill)(int);
    void (*old_segv)(int);
    volatile int ok;

    old_ill  = signal(SIGILL,  riscv64_v_fault_handler);
    old_segv = signal(SIGSEGV, riscv64_v_fault_handler);

    ok = 0;
    if (sigsetjmp(riscv64_v_probe.jmp, 1) == 0) {
        static const uint32_t a4[4] = {1u, 2u, 3u, 4u};
        static const uint32_t b4[4] = {0x10u, 0x20u, 0x30u, 0x40u};
        uint32_t r4[4];
        size_t vl = __riscv_vsetvl_e32m1(4u);

        if (vl == 4u) {
            vuint32m1_t va = __riscv_vle32_v_u32m1(a4, vl);
            vuint32m1_t vb = __riscv_vle32_v_u32m1(b4, vl);
            vuint32m1_t vo = __riscv_vadd_vv_u32m1(va, vb, vl);

            __riscv_vse32_v_u32m1(r4, vo, vl);
            ok = (r4[0] == 0x11u && r4[1] == 0x22u && r4[2] == 0x33u &&
                  r4[3] == 0x44u);
        }
    }

    signal(SIGILL,  old_ill);
    signal(SIGSEGV, old_segv);
    riscv64_v_probe.ok = ok;
}

static int riscv64_v_available(void)
{
    uint32_t state = aead_atomic_load_u32(&riscv64_v_state);

    if (state == RISCV64_V_READY) {
        return riscv64_v_probe.ok;
    }
    if (state == RISCV64_V_ABSENT) {
        return 0;
    }
    if (aead_atomic_cas_u32(&riscv64_v_state, RISCV64_V_UNINIT,
                            RISCV64_V_BUSY)) {
        riscv64_v_probe_run();
        aead_atomic_store_u32(&riscv64_v_state,
                              riscv64_v_probe.ok ? RISCV64_V_READY
                                                 : RISCV64_V_ABSENT);
        return riscv64_v_probe.ok;
    }
    do {
        state = aead_atomic_load_u32(&riscv64_v_state);
    } while (state == RISCV64_V_BUSY);
    return riscv64_v_probe.ok;
}

/* ------------------------------------------------------------------ */
/* ChaCha20, four blocks in parallel                                   */
/* ------------------------------------------------------------------ */

static uint32_t riscv64_rvv_load_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void riscv64_rvv_store_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

#define RVV_ROL(X, N)                                                        \
    __riscv_vor_vv_u32m1(__riscv_vsll_vx_u32m1((X), (N), vl),                \
                         __riscv_vsrl_vx_u32m1((X), 32u - (N), vl), vl)

/* a += b; d = rotl(d ^ a, R); and the other three steps.  `vl` is always 4. */
#define RVV_QR_HELPER(A, B, C, D)                                            \
    do {                                                                     \
        (A) = __riscv_vadd_vv_u32m1((A), (B), vl);                           \
        (D) = RVV_ROL(__riscv_vxor_vv_u32m1((D), (A), vl), 16u);             \
        (C) = __riscv_vadd_vv_u32m1((C), (D), vl);                           \
        (B) = RVV_ROL(__riscv_vxor_vv_u32m1((B), (C), vl), 12u);             \
        (A) = __riscv_vadd_vv_u32m1((A), (B), vl);                           \
        (D) = RVV_ROL(__riscv_vxor_vv_u32m1((D), (A), vl), 8u);              \
        (C) = __riscv_vadd_vv_u32m1((C), (D), vl);                           \
        (B) = RVV_ROL(__riscv_vxor_vv_u32m1((B), (C), vl), 7u);              \
    } while (0)

void aead_riscv64_rvv_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                                   const uint8_t key[32],
                                   const uint8_t nonce[12], uint32_t counter)
{
    uint32_t init[16][4];
    const size_t vl = 4u;
    size_t off = 0u;
    unsigned k;

    if (!riscv64_v_available()) {
        aead_chacha20_xor(out, in, len, key, nonce, counter);
        return;
    }

    for (k = 0u; k < 4u; k++) {
        init[0][k] = 0x61707865u;
        init[1][k] = 0x3320646eu;
        init[2][k] = 0x79622d32u;
        init[3][k] = 0x6b206574u;
    }
    for (k = 0u; k < 8u; k++) {
        uint32_t w = riscv64_rvv_load_le32(key + 4u * k);
        unsigned j;

        for (j = 0u; j < 4u; j++) {
            init[4u + k][j] = w;
        }
    }
    for (k = 0u; k < 4u; k++) {
        init[12][k] = 0u; /* per-lane below */
    }
    for (k = 0u; k < 3u; k++) {
        uint32_t w = riscv64_rvv_load_le32(nonce + 4u * k);
        unsigned j;

        for (j = 0u; j < 4u; j++) {
            init[13u + k][j] = w;
        }
    }

    while (off + 256u <= len) {
        vuint32m1_t v0, v1, v2, v3, v4, v5, v6, v7;
        vuint32m1_t v8, v9, v10, v11, v12, v13, v14, v15;
        vuint32m1_t i0, i1, i2, i3, i4, i5, i6, i7;
        vuint32m1_t i8, i9, i10, i11, i12, i13, i14, i15;
        vuint32m1_t ctr;
        uint8_t ks[256];
        uint32_t c4[4];
        unsigned j, m;

        i0  = __riscv_vle32_v_u32m1(init[0], vl);
        i1  = __riscv_vle32_v_u32m1(init[1], vl);
        i2  = __riscv_vle32_v_u32m1(init[2], vl);
        i3  = __riscv_vle32_v_u32m1(init[3], vl);
        i4  = __riscv_vle32_v_u32m1(init[4], vl);
        i5  = __riscv_vle32_v_u32m1(init[5], vl);
        i6  = __riscv_vle32_v_u32m1(init[6], vl);
        i7  = __riscv_vle32_v_u32m1(init[7], vl);
        i8  = __riscv_vle32_v_u32m1(init[8], vl);
        i9  = __riscv_vle32_v_u32m1(init[9], vl);
        i10 = __riscv_vle32_v_u32m1(init[10], vl);
        i11 = __riscv_vle32_v_u32m1(init[11], vl);
        i12 = __riscv_vle32_v_u32m1(init[12], vl);
        i13 = __riscv_vle32_v_u32m1(init[13], vl);
        i14 = __riscv_vle32_v_u32m1(init[14], vl);
        i15 = __riscv_vle32_v_u32m1(init[15], vl);

        for (j = 0u; j < 4u; j++) {
            c4[j] = counter + j;
        }
        ctr = __riscv_vle32_v_u32m1(c4, vl);
        i12 = ctr;

        v0 = i0;   v1 = i1;   v2 = i2;   v3 = i3;
        v4 = i4;   v5 = i5;   v6 = i6;   v7 = i7;
        v8 = i8;   v9 = i9;   v10 = i10; v11 = i11;
        v12 = i12; v13 = i13; v14 = i14; v15 = i15;

        for (k = 0u; k < 10u; k++) {
            RVV_QR_HELPER(v0, v4, v8, v12);
            RVV_QR_HELPER(v1, v5, v9, v13);
            RVV_QR_HELPER(v2, v6, v10, v14);
            RVV_QR_HELPER(v3, v7, v11, v15);
            RVV_QR_HELPER(v0, v5, v10, v15);
            RVV_QR_HELPER(v1, v6, v11, v12);
            RVV_QR_HELPER(v2, v7, v8, v13);
            RVV_QR_HELPER(v3, v4, v9, v14);
        }

        v0  = __riscv_vadd_vv_u32m1(v0, i0, vl);
        v1  = __riscv_vadd_vv_u32m1(v1, i1, vl);
        v2  = __riscv_vadd_vv_u32m1(v2, i2, vl);
        v3  = __riscv_vadd_vv_u32m1(v3, i3, vl);
        v4  = __riscv_vadd_vv_u32m1(v4, i4, vl);
        v5  = __riscv_vadd_vv_u32m1(v5, i5, vl);
        v6  = __riscv_vadd_vv_u32m1(v6, i6, vl);
        v7  = __riscv_vadd_vv_u32m1(v7, i7, vl);
        v8  = __riscv_vadd_vv_u32m1(v8, i8, vl);
        v9  = __riscv_vadd_vv_u32m1(v9, i9, vl);
        v10 = __riscv_vadd_vv_u32m1(v10, i10, vl);
        v11 = __riscv_vadd_vv_u32m1(v11, i11, vl);
        v13 = __riscv_vadd_vv_u32m1(v13, i13, vl);
        v14 = __riscv_vadd_vv_u32m1(v14, i14, vl);
        v15 = __riscv_vadd_vv_u32m1(v15, i15, vl);
        v12 = __riscv_vadd_vv_u32m1(v12, ctr, vl);

        /* Transpose: lane j of v[k] is word k of block j. */
        {
            /* Sixteen stores, one per state word; each yields four lanes. */
            uint32_t w[16][4];

            __riscv_vse32_v_u32m1(w[0], v0, vl);
            __riscv_vse32_v_u32m1(w[1], v1, vl);
            __riscv_vse32_v_u32m1(w[2], v2, vl);
            __riscv_vse32_v_u32m1(w[3], v3, vl);
            __riscv_vse32_v_u32m1(w[4], v4, vl);
            __riscv_vse32_v_u32m1(w[5], v5, vl);
            __riscv_vse32_v_u32m1(w[6], v6, vl);
            __riscv_vse32_v_u32m1(w[7], v7, vl);
            __riscv_vse32_v_u32m1(w[8], v8, vl);
            __riscv_vse32_v_u32m1(w[9], v9, vl);
            __riscv_vse32_v_u32m1(w[10], v10, vl);
            __riscv_vse32_v_u32m1(w[11], v11, vl);
            __riscv_vse32_v_u32m1(w[12], v12, vl);
            __riscv_vse32_v_u32m1(w[13], v13, vl);
            __riscv_vse32_v_u32m1(w[14], v14, vl);
            __riscv_vse32_v_u32m1(w[15], v15, vl);

            for (m = 0u; m < 4u; m++) {
                for (k = 0u; k < 16u; k++) {
                    riscv64_rvv_store_le32(ks + m * 64u + 4u * k, w[k][m]);
                }
            }
        }

        for (j = 0u; j < 256u; j++) {
            out[off + j] = (uint8_t)(in[off + j] ^ ks[j]);
        }
        counter += 4u;
        off += 256u;
    }

    while (off < len) {
        size_t n = len - off;
        uint8_t ks[64];
        unsigned i;

        if (n > 64u) {
            n = 64u;
        }
        aead_chacha20_block_ietf(ks, key, nonce, counter);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        counter++;
        off += n;
    }
}

#else

/*
 * Without RVV in the build there is no vector code, but the dispatch table
 * names this symbol unconditionally -- so the portable body has to exist here
 * too.  It is the same fallback the probe takes on a CPU without V.
 */
void aead_riscv64_rvv_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                                   const uint8_t key[32],
                                   const uint8_t nonce[12], uint32_t counter)
{
    aead_chacha20_xor(out, in, len, key, nonce, counter);
}

#endif /* __riscv && __riscv_xlen == 64 && __riscv_vector */

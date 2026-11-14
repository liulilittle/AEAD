/*
 * aead_key_expand.c -- the one key-schedule entry point used at key-init time.
 *
 * aead_key_init() used to call aead_aes_expand_key() (the portable, table-free
 * schedule) unconditionally, so every fresh context paid ~10k TSC cycles for
 * SubBytes even on a CPU with AES-NI.  The accelerated block kernels consume
 * the standard FIPS-197 schedule, so the schedule itself is a pure data
 * transform and may be produced by whichever backend the context latched.
 *
 * This file is that dispatch.  It is deliberately separate from
 * aead_dispatch.c: the backend *kernel* table (aead_backend_ops) is the wrong
 * home for a key schedule, because a schedule is not an operation a mode calls
 * on a live context and because the table is append-only internal policy.
 * A dedicated dispatcher keeps the accelerated schedule next to the kernels
 * that provide it and the fallback in one place.
 *
 * Fallback: a backend with no accelerated schedule (SOFT, or an architecture
 * without one) returns through the portable path, so a build without any
 * accelerated schedule behaves exactly as before.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_internal.h"
#include "aead_soft_internal.h"

#if defined(AEAD_ARCH_X86_64)
#  include "../x86/aead_x86_internal.h"
#endif

void aead_aes_expand_key_auto(uint8_t *rk, const uint8_t *key, size_t key_len,
                              unsigned *rounds, aead_backend backend)
{
#if defined(AEAD_ARCH_X86_64)
    switch (backend) {
    case AEAD_BACKEND_AESNI:
    case AEAD_BACKEND_AVX2:
    case AEAD_BACKEND_VAES:
    case AEAD_BACKEND_AVX512:
    case AEAD_BACKEND_GFNI:
        /*
         * Every accelerated x86 backend runs on AES-NI, and GFNI implies the
         * AES-NI feature on every part that implements it; the GFNI S-box
         * schedule is therefore valid for all of them.  The availability gate
         * is on GFNI because that is the instruction the kernel executes.
         */
        if (aead_backend_available(AEAD_BACKEND_GFNI)) {
            aead_aes_expand_key_gfni(rk, key, key_len, rounds);
            return;
        }
        break;
    default:
        break;
    }
#else
    (void)backend;
#endif

    aead_aes_expand_key(rk, key, key_len, rounds);
}

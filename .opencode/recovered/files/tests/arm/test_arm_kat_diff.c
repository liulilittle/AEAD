/*
 * test_arm_kat_diff.c -- exhaustive NEON-vs-SOFT differential over every KAT
 * vector in tests/vectors.
 *
 * The other arm tests compare a handful of representative lengths.  This one
 * walks the actual published vector tables (kat_aes.h ECB/CBC/CTR/CFB/OFB,
 * kat_gcm.h, kat_sm4.h) and requires the two backends to agree byte for byte
 * on every one of them, in both directions.  It is the in-process form of
 * "run the whole KAT suite with AEAD_FORCE_BACKEND=neon and with =soft and
 * compare the results", without needing two processes.
 *
 * Both backends are latched explicitly (aead_key_init_ex), so the test is
 * skipped when AEAD_FORCE_BACKEND is in effect: D6 forbids latching a backend
 * the environment did not name, and that refusal is correct behaviour rather
 * than a failure of this comparison.  The forced runs are covered by the
 * absolute KATs in test_arm_backend.c.
 *
 * Copyright waived (CC0-1.0).
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_arm_internal.h"

#include "vectors/kat_aes.h"
#include "vectors/kat_gcm.h"
#include "vectors/kat_sm4.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define DIFF_MAX 256u

static int forced_somewhere(void)
{
    const char *forced = aead_test_forced_backend();

    return (forced != NULL && forced[0] != '\0') ? 1 : 0;
}

static size_t decode(const char *hex, uint8_t *buf, size_t cap)
{
    size_t n = 0u;

    if (hex == NULL || hex[0] == '\0') {
        return 0u;
    }
    if (aead_hex_decode(hex, buf, cap, &n) != 0) {
        return (size_t)-1;
    }
    return n;

/*
 * test_tls_legacy.c -- OpenSSL 3.0.13 differential test for TLS 1.0/1.1/1.2.
 *
 * The vectors come from tests/api/tls_legacy_oracle.h, produced by
 * tests/api/tls_legacy_oracle.c, which runs REAL in-process handshakes against
 * OpenSSL 3.0.13 (client thread vs server thread over a socketpair) and
 * captures, per case:
 *
 *   - the handshake secrets (client/server random, master_secret) via keylog,
 *   - the RFC 5705 exporter output (with and without a context),
 *   - one application-data record (its body, i.e. everything after the 5-byte
 *     header) and the plaintext.
 *
 * This test then derives the key block from the captured master_secret with
 * THIS library's TLS 1.0/1.1 (MD5+SHA-1) or TLS 1.2 (SHA-256) PRF and
 * recomputes the RFC 5705 exporter (with and without a context) from the same
 * inputs, comparing byte-for-byte with OpenSSL's SSL_export_keying_material
 * output.  Agreement is therefore a byte-level proof that this library's key
 * schedule matches OpenSSL's real handshake.  The captured record body and
 * plaintext are carried in the vectors for completeness but are not consumed
 * here: the record-layer interop is covered by the independent Python oracle
 * (tests/modes/test_tls_record.c and its ref_records.py generator).
 *
 * No libcrypto is linked; the s390x gate builds this source unchanged.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_kdf.h>
#include <aead/aead_tls.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "tls_legacy_oracle.h"

#define BIG 512u

/*
 * Derive the client write key/MAC/IV material from the captured master_secret
 * and open the captured record.  `is_tls10_prf` selects the MD5+SHA-1 PRF.
 */
static void check_case(const char *name, uint16_t version, uint16_t suite_id,
                        int is_tls10_prf, const uint8_t *cr,
                        const uint8_t *sr, const uint8_t *master,
                        const uint8_t *rec_body, size_t rec_body_len,
                        const uint8_t *rec_pt, size_t rec_pt_len,
                        const uint8_t *exp, const uint8_t *exp_ctx,
                        const uint8_t *ctx, size_t ctx_len)
{
    const aead_tls_suite_info *s = aead_tls_suite_find(suite_id);
    uint8_t keyblock[128];
    uint8_t got[BIG];
    size_t keyblock_len;
    size_t off;
    size_t mac_len;
    size_t key_len;
    size_t iv_len;





































































    AEAD_CHECK_MSG(rc == AEAD_OK, name);
    AEAD_CHECK_EQ_MEM(got, exp_ctx, 32u);
}

AEAD_TEST(tls_legacy_openssl_records)
{
    static const uint8_t context[4] = { 0x01u, 0x02u, 0x03u, 0x04u };

    /* TLS 1.0: AES128-SHA, MD5+SHA-1 PRF, no explicit IV. */
    check_case("tls10", TLS10_VERSION, 0x002Fu, 1,
               tls10_cr, tls10_sr, tls10_master, tls10_rec_body,
               sizeof(tls10_rec_body), tls10_rec_pt, sizeof(tls10_rec_pt),
               tls10_export, tls10_export_ctx, context, sizeof(context));

    /* TLS 1.1: AES128-SHA, MD5+SHA-1 PRF, explicit IV in the record. */
    check_case("tls11", TLS11_VERSION, 0x002Fu, 1,
               tls11_cr, tls11_sr, tls11_master, tls11_rec_body,
               sizeof(tls11_rec_body), tls11_rec_pt, sizeof(tls11_rec_pt),
               tls11_export, tls11_export_ctx, context, sizeof(context));

    /* TLS 1.2 CBC: ECDHE-RSA-AES128-SHA, SHA-256 PRF. */
    check_case("tls12cbc", TLS12CBC_VERSION, 0xC013u, 0,
               tls12cbc_cr, tls12cbc_sr, tls12cbc_master, tls12cbc_rec_body,
               sizeof(tls12cbc_rec_body), tls12cbc_rec_pt,
               sizeof(tls12cbc_rec_pt), tls12cbc_export,
               tls12cbc_export_ctx, context, sizeof(context));

    /* TLS 1.2 AEAD: ECDHE-RSA-AES128-GCM-SHA256, SHA-256 PRF. */
    check_case("tls12aead", TLS12AEAD_VERSION, 0xC02Fu, 0,
               tls12aead_cr, tls12aead_sr, tls12aead_master,
               tls12aead_rec_body, sizeof(tls12aead_rec_body),
               tls12aead_rec_pt, sizeof(tls12aead_rec_pt), tls12aead_export,
               tls12aead_export_ctx, context, sizeof(context));
}

/* ------------------------------------------------------------------ */
/* Contract / edge cases                                               */
/* ------------------------------------------------------------------ */

AEAD_TEST(tls_legacy_contract)
{
    uint8_t out[48];

    /* NULL arguments are rejected, not silently dereferenced. */
    AEAD_CHECK(aead_tls10_master_secret(tls10_master, 1u, tls10_cr, tls10_sr,
                                        out)
               == AEAD_OK);
    AEAD_CHECK(aead_tls10_master_secret(tls10_master, 1u, NULL, tls10_sr, out)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls10_master_secret(tls10_master, 1u, tls10_cr, NULL, out)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls10_master_secret(tls10_master, 1u, tls10_cr, tls10_sr,
                                        NULL)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls10_key_block(NULL, tls10_cr, tls10_sr, out, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_tls10_finished(NULL, 1, NULL, 0u, out)
               == AEAD_ERR_NULL_PTR);
    /* A NULL out with a non-zero length is rejected. */
    AEAD_CHECK(aead_tls10_key_block(tls10_master, tls10_cr, tls10_sr, NULL, 4u)
               == AEAD_ERR_NULL_PTR);
}

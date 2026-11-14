


















 *     buffer; the caller keeps that buffer alive for the lifetime of the
 *     parsed certificate.  This matches the TLS Certificate message, which
 *     already owns the DER bytes.
 *   - No OpenSSL dependency.  The differential test links OpenSSL only to
 *     prove that the accept/reject decision and the verify error code agree
 *     with X509_verify_cert()/X509_check_host().
 *   - Parsing is strict DER (definite lengths only, no trailing bytes) so a
 *     malformed certificate cannot be interpreted differently by us and a
 *     peer.
 *
 * Scope limits (deliberate, documented rather than hidden):
 *   - CRL/OCSP revocation is NOT checked; the API exposes a hook point but
 *     the verifier reports AEAD_X509_ERR_OK for a chain whose only remaining
 *     question is revocation.  Callers that need revocation must do it out of
 *     band.
 *   - Certificate policies, name constraints, proxy certificates and
 *     algorithm-agility OIDs outside the list below are not evaluated.  A
 *     critical extension we do not understand fails validation, exactly as
 *     RFC 5280 requires.
 *   - The verifier never uses the system trust store implicitly: anchors are
 *     always caller-supplied.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_X509_H
#define AEAD_X509_H

#include "aead_common.h"
#include "aead_ecc.h"
#include "aead_pubkey.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_X509_MAX_CHAIN 8u
#define AEAD_X509_MAX_SAN   16u
#define AEAD_X509_MAX_CN    4u
#define AEAD_X509_MAX_NAME  512u


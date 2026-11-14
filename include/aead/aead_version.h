/*
 * aead_version.h -- merged contract: version, ABI revision, feature bits.
 */

#ifndef AEAD_VERSION_H
#define AEAD_VERSION_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_VERSION_MAJOR          1
#define AEAD_VERSION_MINOR          0
#define AEAD_VERSION_PATCH          0
#define AEAD_VERSION_STRING         "1.0.0"

/*
 * Bumped only on a binary-incompatible change: a context size that shrinks, an
 * enum value that changes meaning, a struct layout change, or a signature
 * change.  Every context records this value in its header, so a mismatch is
 * AEAD_ERR_ABI_MISMATCH rather than memory corruption.
 */
#define AEAD_ABI_VERSION            1u

#define AEAD_VERSION_MAKE(maj, min, pat) \
    (((uint32_t)(maj) << 16) | ((uint32_t)(min) << 8) | (uint32_t)(pat))
#define AEAD_VERSION_NUMBER \
    AEAD_VERSION_MAKE(AEAD_VERSION_MAJOR, AEAD_VERSION_MINOR, AEAD_VERSION_PATCH)

/* "1.0.0".  Static storage, never NULL. */
AEAD_API const char *aead_version_string(void);

/* AEAD_VERSION_NUMBER of the linked library. */
AEAD_API uint32_t aead_version_number(void);

/* AEAD_ABI_VERSION of the linked library. */
AEAD_API uint32_t aead_abi_version(void);

/*
 * Single startup check (audit finding C11/C77).  Verifies that the runtime ABI
 * revision equals AEAD_ABI_VERSION and that every published AEAD_*_BYTES the
 * header knows about equals the library's own table.
 *
 * Returns AEAD_OK or AEAD_ERR_ABI_MISMATCH; never anything else.  Call it once
 * in main() before allocating any context.
 */
AEAD_API aead_status aead_check_abi(void);

/*
 * Capability bits for aead_features().  A bit means "this build contains the
 * capability"; availability on this CPU is a separate question answered by
 * aead_cpu_has() / aead_backend_available().
 */
#define AEAD_FEATURE_AES            0x00000001u
#define AEAD_FEATURE_SM4            0x00000002u
#define AEAD_FEATURE_CHACHA20       0x00000004u
#define AEAD_FEATURE_XTS            0x00000008u
#define AEAD_FEATURE_GCM            0x00000010u
#define AEAD_FEATURE_CCM            0x00000020u
#define AEAD_FEATURE_EAX            0x00000040u
#define AEAD_FEATURE_OCB            0x00000080u
#define AEAD_FEATURE_SIV            0x00000100u
#define AEAD_FEATURE_GCM_SIV        0x00000200u
#define AEAD_FEATURE_SHA256         0x00000400u
#define AEAD_FEATURE_HKDF           0x00000800u
#define AEAD_FEATURE_SIMD           0x00001000u

/* Runtime mask of what this build provides.  Unknown bits must be ignored. */
AEAD_API uint32_t aead_features(void);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_VERSION_H */

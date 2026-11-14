/*
 * sha256_soft.c -- portable SHA-256 (FIPS 180-4), HMAC-SHA256 (RFC 2104) and
 * HKDF-SHA256 (RFC 5869).
 *
 * The compression function is the plain 64-round form: no SHA-NI, no
 * message-schedule table beyond the 64-word W array, no secret-dependent
 * branch.  The three APIs are layered here because they share the same block
 * function and the library must not depend on a second hash implementation.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Compression function                                                */
/* ------------------------------------------------------------------ */

static const uint32_t aead_sha256_k[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
    0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
    0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
    0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static const uint32_t aead_sha256_iv[8] = {
    0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
    0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
};

static uint32_t aead_rotr32(uint32_t x, unsigned n)
{
    return (x >> n) | (x << (32u - n));
}

/* Exported so the generic digest layer (aead_digest.h) can share this portable
 * compression function instead of carrying a second copy. */
void aead_sha256_compress(uint32_t state[8], const uint8_t block[64]);
void aead_sha256_compress_bulk(uint32_t state[8], const uint8_t *data,
                               size_t nblocks);

/*
 * The schedule lives in a caller-provided array so the bulk entry point can
 * reuse one buffer for a whole run and wipe it once, instead of paying a
 * volatile byte-store pass over 256 bytes per 64-byte block.



























































    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

void aead_sha256_compress(uint32_t state[8], const uint8_t block[64])
{
    uint32_t w[64];

    aead_sha256_block(state, block, w);
    aead_secure_zero(w, sizeof(w));
}

void aead_sha256_compress_bulk(uint32_t state[8], const uint8_t *data,
                               size_t nblocks)
{
    uint32_t w[64];
    size_t b;

    for (b = 0u; b < nblocks; b++) {
        aead_sha256_block(state, data + 64u * b, w);
    }
    aead_secure_zero(w, sizeof(w));
}

/* ------------------------------------------------------------------ */
/* Private context layout                                              */
/* ------------------------------------------------------------------ */

/*
 * AEAD_SHA256_CTX_BYTES (192) is the published size:
 *   0   16  header
 *   16  32  state
 *   48   8  bit counter
 *   56 128  block buffer (only the first 64 bytes are used by this path; the
 *           second 64 are reserved for the SHA-NI two-block path)
 *   184  8  pad
 *
 * Buffering is per 64-byte block, so the buffer offset never exceeds 64: the

#include "hexio.h"

#include <stdio.h>
#include <string.h>

#if defined(_MSC_VER)
#  include <intrin.h>
#endif

/* ------------------------------------------------------------------ */
/* Hex                                                                 */
/* ------------------------------------------------------------------ */

static const char k_hex_digits[] = "0123456789abcdef";

static int hex_nibble(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

size_t aead_hex_encode(const void *data, size_t len, char *out, size_t out_cap)
{
    const unsigned char *p = (const unsigned char *)data;
    size_t i;

    if (out == NULL || out_cap < len * 2u + 1u) {
        return 0;
    }
    for (i = 0; i < len; i++) {
        out[i * 2u] = k_hex_digits[p[i] >> 4];
        out[i * 2u + 1u] = k_hex_digits[p[i] & 0x0fu];
    }
    out[len * 2u] = '\0';
    return len * 2u;
}

int aead_hex_decode(const char *hex, void *out, size_t out_cap, size_t *out_len)
{
    unsigned char *dst = (unsigned char *)out;
    size_t n, i;

    if (hex == NULL || out == NULL) {
        return -1;
    }
    n = strlen(hex);
    if ((n % 2u) != 0u) {
        return -1;
    }
    if (n / 2u > out_cap) {
        return -1;
    }
    for (i = 0; i < n; i += 2u) {
        int hi = hex_nibble(hex[i]);
        int lo = hex_nibble(hex[i + 1u]);
        if (hi < 0 || lo < 0) {
            return -1;
        }
        dst[i / 2u] = (unsigned char)((hi << 4) | lo);
    }
    if (out_len != NULL) {
        *out_len = n / 2u;
    }
    return 0;
}

const char *aead_hex_trunc(const void *data, size_t len)
{
    return aead_hex_trunc_n(data, len, 64u);
}

const char *aead_hex_trunc_n(const void *data, size_t len, size_t max_bytes)
{
    static char bufs[4][256];
    static unsigned slot;
    char *buf = bufs[slot % 4u];
    size_t shown;
    size_t i;
    size_t pos = 0;
    const unsigned char *p = (const unsigned char *)data;

    slot++;

    if (max_bytes > 64u) {
        max_bytes = 64u;
    }
    shown = (len < max_bytes) ? len : max_bytes;

    if (data == NULL) {
        strcpy(buf, "(null)");
        return buf;
    }
    if (len == 0) {
        strcpy(buf, "(empty)");
        return buf;
    }

    for (i = 0; i < shown; i++) {
        buf[pos++] = k_hex_digits[p[i] >> 4];
        buf[pos++] = k_hex_digits[p[i] & 0x0fu];
    }
    if (shown < len) {
        buf[pos++] = '.';
        buf[pos++] = '.';
        buf[pos++] = '.';
    }
    buf[pos] = '\0';
    return buf;
}

/* ------------------------------------------------------------------ */
/* PRNG                                                                */
/* ------------------------------------------------------------------ */

static uint64_t splitmix64(uint64_t *state)
{
    uint64_t z;

    *state += 0x9e3779b97f4a7c15ULL;
    z = *state;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static uint64_t rotl64(uint64_t x, int k)
{
    return (x << k) | (x >> (64 - k));
}

void aead_prng_seed(aead_prng *prng, uint64_t seed)
{
    uint64_t sm = seed;
    int i;

    for (i = 0; i < 4; i++) {
        prng->s[i] = splitmix64(&sm);
    }
    if ((prng->s[0] | prng->s[1] | prng->s[2] | prng->s[3]) == 0u) {
        prng->s[0] = 0x9e3779b97f4a7c15ULL;
    }
}

uint64_t aead_prng_next(aead_prng *prng)
{
    uint64_t *s = prng->s;
    uint64_t result = rotl64(s[1] * 5u, 7) * 9u;
    uint64_t t = s[1] << 17;

    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rotl64(s[3], 45);

    return result;
}

void aead_prng_bytes(aead_prng *prng, void *out, size_t len)
{
    unsigned char *dst = (unsigned char *)out;
    size_t i = 0;

    while (i < len) {
        uint64_t v = aead_prng_next(prng);
        int b;
        for (b = 0; b < 8 && i < len; b++) {
            dst[i++] = (unsigned char)(v & 0xffu);
            v >>= 8;
        }
    }
}

uint64_t aead_prng_below(aead_prng *prng, uint64_t bound)
{
    if (bound == 0u) {
        return 0u;
    }
    return aead_prng_next(prng) % bound;
}

/* ------------------------------------------------------------------ */
/* Cycle counter                                                       */
/* ------------------------------------------------------------------ */

#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || \
    defined(_M_IX86)
#  define AEAD_HAVE_RDTSC 1
#elif defined(__aarch64__) || defined(_M_ARM64)
#  define AEAD_HAVE_CNTVCT 1
#endif

int aead_cycles_available(void)
{
#if defined(AEAD_HAVE_RDTSC) || defined(AEAD_HAVE_CNTVCT)
    return 1;
#else
    return 0;
#endif
}

uint64_t aead_cycles_now(void)
{
#if defined(AEAD_HAVE_RDTSC) && (defined(_MSC_VER) || defined(__clang__))
    return (uint64_t)__rdtsc();
#elif defined(AEAD_HAVE_RDTSC)
    uint32_t lo, hi;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | (uint64_t)lo;
#elif defined(AEAD_HAVE_CNTVCT) && defined(_MSC_VER)
    return (uint64_t)_ReadStatusReg(ARM64_CNTVCT_EL0);
#elif defined(AEAD_HAVE_CNTVCT)
    uint64_t v;
    __asm__ __volatile__("isb\n\tmrs %0, cntvct_el0" : "=r"(v));
    return v;
#else
    return 0u;
#endif
}

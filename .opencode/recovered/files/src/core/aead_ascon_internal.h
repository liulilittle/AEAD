








































































AEAD_INLINE uint64_t aead_ascon_round_constant(unsigned i)
{
    static const uint64_t rc[AEAD_ASCON_ROUNDS] = {
        0xf0ull, 0xe1ull, 0xd2ull, 0xc3ull, 0xb4ull, 0xa5ull,
        0x96ull, 0x87ull, 0x78ull, 0x69ull, 0x5aull, 0x4bull
    };

    return rc[i];
}

/* p[12] starting at round `first` (0 for the full 12 rounds, 4 for p[8]). */
AEAD_INLINE void aead_ascon_p(uint64_t x[5], unsigned first)
{
    unsigned r;

    for (r = first; r < AEAD_ASCON_ROUNDS; r++) {
        aead_ascon_round(x, aead_ascon_round_constant(r));
    }

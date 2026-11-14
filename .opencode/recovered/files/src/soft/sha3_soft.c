


































































































                     s3  = state[3],  s5  = state[5],  s16 = state[16],
                     s8  = state[8],  s21 = state[21], s24 = state[24],
                     s4  = state[4],  s15 = state[15], s23 = state[23],
                     s19 = state[19], s13 = state[13], s12 = state[12],
                     s2  = state[2],  s20 = state[20], s14 = state[14],
                     s22 = state[22], s9  = state[9],  s6  = state[6];

            state[10] = AEAD_KECCAK_ROTL(s1,   1);
            state[7]  = AEAD_KECCAK_ROTL(s10,  3);
            state[11] = AEAD_KECCAK_ROTL(s7,   6);
            state[17] = AEAD_KECCAK_ROTL(s11, 10);
            state[18] = AEAD_KECCAK_ROTL(s17, 15);
            state[3]  = AEAD_KECCAK_ROTL(s18, 21);
            state[5]  = AEAD_KECCAK_ROTL(s3,  28);
            state[16] = AEAD_KECCAK_ROTL(s5,  36);
            state[8]  = AEAD_KECCAK_ROTL(s16, 45);
            state[21] = AEAD_KECCAK_ROTL(s8,  55);
            state[24] = AEAD_KECCAK_ROTL(s21,  2);
            state[4]  = AEAD_KECCAK_ROTL(s24, 14);
            state[15] = AEAD_KECCAK_ROTL(s4,  27);
            state[23] = AEAD_KECCAK_ROTL(s15, 41);
            state[19] = AEAD_KECCAK_ROTL(s23, 56);
            state[13] = AEAD_KECCAK_ROTL(s19,  8);
            state[12] = AEAD_KECCAK_ROTL(s13, 25);
            state[2]  = AEAD_KECCAK_ROTL(s12, 43);
            state[20] = AEAD_KECCAK_ROTL(s2,  62);
            state[14] = AEAD_KECCAK_ROTL(s20, 18);
            state[22] = AEAD_KECCAK_ROTL(s14, 39);
            state[9]  = AEAD_KECCAK_ROTL(s22, 61);
            state[6]  = AEAD_KECCAK_ROTL(s9,  20);
            state[1]  = AEAD_KECCAK_ROTL(s6,  44);
        }

        /* chi: row-wise, five lanes at a time. */
        {
            unsigned y;

            for (y = 0u; y < 25u; y += 5u) {
                uint64_t c0 = state[y],     c1 = state[y + 1u];
                uint64_t c2 = state[y + 2u], c3 = state[y + 3u];
                uint64_t c4 = state[y + 4u];

                state[y]      = c0 ^ ((~c1) & c2);
                state[y + 1u] = c1 ^ ((~c2) & c3);
                state[y + 2u] = c2 ^ ((~c3) & c4);
                state[y + 3u] = c3 ^ ((~c4) & c0);
                state[y + 4u] = c4 ^ ((~c0) & c1);
            }
        }

        /* iota */
        state[0] ^= aead_keccak_rndc[round];
    }
}

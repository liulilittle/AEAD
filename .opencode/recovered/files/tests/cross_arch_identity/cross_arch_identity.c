




















































































































    }

    /* Digests: every algorithm, one fixed input. */
    {
        static const aead_digest_alg algs[] = {
            AEAD_DIGEST_MD5, AEAD_DIGEST_SHA1, AEAD_DIGEST_SHA224,
            AEAD_DIGEST_SHA256, AEAD_DIGEST_SHA384, AEAD_DIGEST_SHA512,
            AEAD_DIGEST_SHA512_224, AEAD_DIGEST_SHA512_256,
            AEAD_DIGEST_SHA3_224, AEAD_DIGEST_SHA3_256, AEAD_DIGEST_SHA3_384,
            AEAD_DIGEST_SHA3_512, AEAD_DIGEST_BLAKE2B, AEAD_DIGEST_BLAKE2S,
            AEAD_DIGEST_SM3, AEAD_DIGEST_ASCON_HASH256
        };
        uint8_t md[64];

        for (n = 0; n < sizeof(algs) / sizeof(algs[0]); n++) {
            size_t outlen = 64;
            if (aead_digest(algs[n], g_pt, sizeof(g_pt), md, sizeof(md),
                            &outlen) != AEAD_OK) {
                printf("digest %u failed\n", n);
                return 1;
            }
            mix(md, outlen);
        }
        report("digests");
    }

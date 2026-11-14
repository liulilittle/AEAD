


























































































































































































































































    return memcmp(acc, again, sizeof(acc)) == 0;
}

/* RFC 8439 section 2.5.2. */
static const uint8_t sp4_p1305_key[32] = {
    0x85, 0xd6, 0xbe, 0x78, 0x57, 0x55, 0x6d, 0x33,
    0x7f, 0x44, 0x52, 0xfe, 0x42, 0xd5, 0x06, 0xa8,
    0x01, 0x03, 0x80, 0x8a, 0xfb, 0x0d, 0xb2, 0xfd,
    0x4a, 0xbf, 0xf6, 0xaf, 0x41, 0x49, 0xf5, 0x1b
};
static const uint8_t sp4_p1305_msg[34] = {
    'C', 'r', 'y', 'p', 't', 'o', 'g', 'r', 'a', 'p', 'h', 'i', 'c', ' ', 'F',
    'o', 'r', 'u', 'm', ' ', 'R', 'e', 's', 'e', 'a', 'r', 'c', 'h', ' ', 'G',
    'r', 'o', 'u', 'p'
};
static const uint8_t sp4_p1305_tag[16] = {
    0xa8, 0x06, 0x1d, 0xc1, 0x30, 0x51, 0x36, 0xc6,
    0xc2, 0x2b, 0x8b, 0xaf, 0x0c, 0x01, 0x27, 0xa9
};

static int sp4_check_poly1305(const aead_backend_ops *ops)
{
    uint8_t tag[16];
    uint8_t ref[16];

    ops->poly1305(tag, sp4_p1305_key, sp4_p1305_msg, sizeof(sp4_p1305_msg));
    if (memcmp(tag, sp4_p1305_tag, sizeof(tag)) != 0) {
        return 0;
    }
    aead_poly1305_soft(ref, sp4_p1305_key, sp4_p1305_msg,
                       sizeof(sp4_p1305_msg));
    return memcmp(tag, ref, sizeof(tag)) == 0;
}

/*
 * The fused kernel must agree with running CTR and GHASH separately: the same
 * keystream, the same tag state, and the counter/accumulator advanced.
 */
static int sp4_check_gcm_fused(const aead_backend_ops *ops)
{
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t drk[AEAD_AES_RK_BYTES];
    uint8_t ctr1[16];
    uint8_t ctr2[16];
    uint8_t in[512];
    uint8_t out1[512];
    uint8_t out2[512];
    uint8_t acc1[16];
    uint8_t acc2[16];
    uint8_t h[16];
    unsigned rounds = 0u;
    unsigned i;

    if (ops->gcm_fused == NULL || ops->aes_ctr == NULL || ops->ghash == NULL) {
        return 1; /* nothing published, nothing to check */
    }
    for (i = 0u; i < sizeof(in); i++) {
        in[i] = (uint8_t)(i * 29u + 1u);

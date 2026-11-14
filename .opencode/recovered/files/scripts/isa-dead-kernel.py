
































































# Every function below is unreachable in the built library AND that is a
# deliberate, measured decision -- not an unwired acceleration.  The gate mode
# fails on anything NOT in this table, so a new dead kernel still gets caught.
#
# The bar for an entry: (1) the body contains no instruction that makes it
# faster than the portable path, or the probe is superseded; (2) a document
# records the measurement.  "We never got round to it" is NOT an entry.
KNOWN_DEAD = {
    # name: (arch list or '*', reason)
    'aead_arm_sve2_sha256_blocks': (
        'aarch64,arm32',
        'SVE2 has no SHA-2 instruction: disp of this body shows 0 '
        'sha256h/sha256h2/sha256su0/sha256su1, only generic SVE plus 96 xar '
        '(SHA3 ext) rotates. On arm32 SVE does not exist at all. The real '
        'SHA-256 acceleration is src/arm/sha256_ce.c (FEAT_SHA2) and IS wired. '
        'See build/DELIVERY.md gap #3 and SP90.'),
    'aead_arm_sve_available': (
        'aarch64,arm32',
        'Probe for SVE (v1), which nothing needs: only the SVE2 ChaCha20 '
        'kernel is wired, and it gates on aead_arm_sve2_available().'),
    'aead_loongarch_aes_expand_key': (
        'loongarch64',
        'Scalar duplicate of aead_aes_expand_key() that rebuilds the AES '
        'S-box from GF(2^8) arithmetic on every call. Census: vec=0, '
        'crypto=0. Key setup uses the portable schedule, which is faster; '
        'wiring this would be a regression.'),
    'aead_loongarch_lsx_sha256_blocks': (
        'loongarch64',
        'Name says LSX, body is scalar (census vec=0; disassembly is byte '
        'loads + la_sha256_compress). D-286 class: the name lies. LoongArch '
        'has no SHA-2 vector instruction, so there is nothing to wire. '
        'See build/DELIVERY.md gap #7.'),
    'aead_x86_avx2_available': (
        'x86_64',
        'Probe superseded by aead_cpu_has(AEAD_CPU_AVX2), which is what '
        'src/soft/digest_api.c actually tests for the BLAKE2/MD5 tiers.'),
    'aead_x86_md5_avx2_available': (
        'x86_64',
        'Probe superseded by aead_cpu_has(AEAD_CPU_AVX2); see above.'),
}

# `aead_x-0x4` -> `aead_x`
ADDEND = re.compile(r'[-+]0x[0-9a-fA-F]+$')
# `.text+0x1a40` -> (section, offset); a bare `.text` means offset 0.

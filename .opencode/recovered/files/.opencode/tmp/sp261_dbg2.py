import io, sys
sys.path.insert(0, '/mnt/f/AEAD/scripts')
import importlib.util
spec = importlib.util.spec_from_file_location('g', '/mnt/f/AEAD/scripts/check-doc-signatures.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)

tests = [
    'const uint8_t sk_seed[16]',
    'const uint8_t sk_prf[16]',
    'const uint8_t *sk_seed',
    'const uint8_t sk_seed[16],',
    'uint8_t *pk',
    'size_t pk_cap',
    'uint8_t opt_rand[16]',
    'const uint8_t *opt_rand',
    'aead_pq_slhdsa_alg a',
    'const aead_rsa_priv *priv',
    'aead_rsa_format format',
    'uint8_t sig[AEAD_ED25519_SIG_BYTES]',
    'const uint8_t seed[32]',
    'const uint8_t *seed',
    'size_t *out_len',
    'aead_ecc_curve c',
    'uint8_t *compressed',
    'size_t compressed_cap',
    'aead_tls_ext_builder *b',
]
for t in tests:
    print('%-42s -> %s' % (t, g.canon_param(t)))


import io, re, sys
sys.argv = ['x']
ROOT = '/mnt/f/AEAD'

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

NAME_TAIL = re.compile(r'\b([a-z_][a-z0-9_]*)\s*(?:\[[^\]]*\]\s*)?$')
NAME_TAIL_MID = re.compile(r'\b([a-z_][a-z0-9_]*)\s*(?:\[[^\]]*\]\s*)?(?=,)')


def canon_param(p):
    p = re.sub(r'/\*.*?\*/', ' ', p, flags=re.S)
    p = re.sub(r'\s+', ' ', p).strip()
    p = NAME_TAIL.sub('', p)
    p = NAME_TAIL_MID.sub('', p)
    if re.search(r'\[[^\]]*\]\s*(,)?$', p) and '*' not in p:
        p = re.sub(r'\[[^\]]*\]\s*(,?)$', r' *\1', p).strip()
    p = p.replace(' ,', ',').replace('( ', '(').replace(' )', ')')
    return re.sub(r'\s+', ' ', p).strip()


tests = [
    'const uint8_t sk_seed[16]',
    'const uint8_t sk_prf[16]',
    'const uint8_t *sk_seed',
    'uint8_t opt_rand[16]',
    'const uint8_t *opt_rand',
    'uint8_t sig[AEAD_ED25519_SIG_BYTES]',
    'const uint8_t seed[32]',
    'aead_rsa_format format',
    'uint8_t *compressed',
    'const aead_rsa_priv *priv',
]
for t in tests:
    print('%-42s -> %s' % (t, canon_param(t)))


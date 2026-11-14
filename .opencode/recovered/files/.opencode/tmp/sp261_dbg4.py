import io, re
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


# Simulate: "const uint8_t sk_seed[16], const uint8_t sk_prf[16], ..."
params = 'const uint8_t sk_seed[16], const uint8_t sk_prf[16], const uint8_t pk_seed[16], uint8_t *pk, size_t pk_cap, uint8_t *sk, size_t sk_cap'
for x in params.split(','):
    print('%-40s -> %s' % (x.strip(), canon_param(x)))


#!/usr/bin/env python3
# SP293: the two "differing" blocks differ only in COMMENTS (the gate strips
# comments).  My probe's norm_lines strips comments too, so why does it report
# a difference?  Because the zh block has an extra line or trailing content.
# Check the token sequences.
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
def toks(b):
    return ' '.join(re.sub(r'\s+', ' ', strip_comments(b)).split()).split()
for rel, idx in [('docs/api/aead_tls_handshake', 1), ('docs/guide/quickstart', 4)]:
    en = os.path.join(ROOT, rel + '.en.md')
    zh = os.path.join(ROOT, rel + '.zh.md')
    be = blocks(io.open(en, encoding='utf-8', errors='replace').read())
    bz = blocks(io.open(zh, encoding='utf-8', errors='replace').read())
    ta = toks(be[idx])
    tb = toks(bz[idx])
    print('=== %s block %d: en=%d tokens, zh=%d tokens ===' % (rel, idx, len(ta), len(tb)))
    for i, (a, b) in enumerate(zip(ta, tb)):
        if a != b:
            print('  first diff at %d: en=%r zh=%r' % (i, a, b))
            break
    else:
        if len(ta) != len(tb):
            print('  length differs: en tail=%r zh tail=%r' % (ta[len(tb):], tb[len(ta):]))


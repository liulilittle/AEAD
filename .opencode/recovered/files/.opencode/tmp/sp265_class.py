#!/usr/bin/env python3
# SP265: classify the 45 undocumented macros as public API vs internal detail.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

DEFINE = re.compile(r'#define\s+([A-Z][A-Z0-9_]*)\s+(.+?)\s*(?:/\*|$)', re.M)

hdr = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in DEFINE.finditer(t):
        hdr.setdefault(m.group(1), (fn, m.group(2).strip()))

# Macros whose value is a "magic" tag or an internal layout constant.
def is_internal(n):
    if 'MAGIC' in n:
        return True
    if n.endswith('_BYTES') and any(k in n for k in
        ('HMAC_CTX', 'TLS13_SCHEDULE', 'SSL3_', 'ED448_', 'ARIA_KEY_PAD',
         'PQ_SLHDSA_MAX_SEED', 'DSA_MAX', 'RSA_MAX')):
        return True
    if n in ('AEAD_ROUND16', 'AEAD_AES_BCAST_BYTES', 'AEAD_SM4_RK_BYTES',
             'AEAD_BLOCK_BYTES', 'AEAD_HDR_BYTES', 'AEAD_MAX_TAG_BYTES',
             'AEAD_SHA256_BLOCK_BYTES'):
        return True
    return False

undoc = [n for n in hdr if not re.search(r'\b%s\b' % re.escape(n),
       io.open(os.devnull).read() or '')]
# Recompute the undocumented set.
DOCS = os.path.join(ROOT, 'docs')
doc_text = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if fn.endswith('.md'):
            doc_text.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
                                    errors='replace').read())
all_doc = '\n'.join(doc_text)

def is_guard(n):
    return n.endswith('_H') or n.endswith('_H_INCLUDED')

undoc = sorted(n for n in hdr if not is_guard(n)
               and not re.search(r'\b%s\b' % re.escape(n), all_doc))

internal = [n for n in undoc if is_internal(n)]
public = [n for n in undoc if not is_internal(n)]
print('=== undocumented public-API macros: %d ===' % len(public))
for n in public:
    print('  %-42s %-24s %s' % (n, hdr[n][0], hdr[n][1][:40]))
print()
print('=== undocumented internal constants: %d ===' % len(internal))
for n in internal:
    print('  %-42s %s' % (n, hdr[n][0]))


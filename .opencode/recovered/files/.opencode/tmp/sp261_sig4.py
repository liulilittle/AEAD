#!/usr/bin/env python3
# SP261: semantic signature comparison -- strip parameter NAMES properly,
# then compare types (with array-size macros normalised to their values).
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)

macros = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in re.finditer(r'#define\s+([A-Z][A-Z0-9_]*)\s+\(?\s*(\d+)\s*\)?\s*(?:/\*|$)',
                         t, re.M):
        macros[m.group(1)] = int(m.group(2))

TYPE_WORDS = set('''void const unsigned signed char short int long float double
size_t uint8_t uint16_t uint32_t uint64_t int8_t int16_t int32_t int64_t
bool struct enum union aead_status'''.split())

def canon_param(p):
    p = re.sub(r'/\*.*?\*/', ' ', p, flags=re.S)
    p = re.sub(r'\s+', ' ', p).strip()
    # A parameter NAME is an identifier followed by ',' or ')' or '[' at the
    # end of the declaration (possibly with array brackets after it).
    # Strip: <ident> [ '[' ... ']' ] before the next top-level separator.
    # Repeatedly remove a trailing identifier that is not a type keyword and
    # is preceded by a type token.
    # Strategy: split on top-level commas, then for each piece remove the
    # LAST identifier that is not part of a type word sequence.
    toks = p.split()
    out = []
    for i, tk in enumerate(toks):
        # Drop a lone identifier that looks like a name (lowercase, not a
        # type word) when it is the last token before a separator.
        pass
    # Simpler: name is the identifier immediately preceding ',' ')' or '['
    # that is not a type keyword. Since the piece is like
    #   "const uint8_t *pub"  or  "uint8_t pub[32]"  or  "size_t *out_len",
    # the name is the LAST identifier that is not a type word, unless the
    # declaration is exactly a type with no name (e.g. "const uint8_t *").
    ids = [t for t in toks if re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]*', t)]
    # Remove identifiers that are names: they are the last id that is not a
    # type word, and are not the only type token.
    type_ids = [t for t in ids if t in TYPE_WORDS or t.startswith('aead_')]
    if len(ids) > len(type_ids):
        # there is at least one name; remove the LAST non-type id
        for idx in range(len(toks) - 1, -1, -1):
            if re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]*', toks[idx]) and \
               toks[idx] not in TYPE_WORDS and not toks[idx].startswith('aead_'):
                del toks[idx]
                break
    p = ' '.join(toks)
    p = re.sub(r'\b([A-Z][A-Z0-9_]{3,})\b',
               lambda m: str(macros.get(m.group(1), m.group(1))), p)
    p = p.replace(' ,', ',').replace('( ', '(').replace(' )', ')')
    return re.sub(r'\s+', ' ', p).strip()

def sig_of(ret, name, params):
    ps = [canon_param(x) for x in params.split(',') if x.strip()]
    return '%s %s(%s)' % (re.sub(r'\s+', ' ', ret).strip(), name, ','.join(ps))

hdr = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in DECL.finditer(t):
        hdr.setdefault(m.group(2), set()).add(
            sig_of(m.group(1), m.group(2), m.group(3)))

pairs = []
for fn in sorted(os.listdir(DOCS)):
    if fn.endswith('.en.md'):
        pairs.append((os.path.join(DOCS, fn), os.path.join(DOCS, fn[:-6] + '.zh.md')))

diffs = []
abbrev = 0
for en, zh in pairs:
    if not os.path.exists(en):
        continue
    for p in (en, zh):
        t = io.open(p, encoding='utf-8', errors='replace').read()
        for m in DECL.finditer(t):
            n = m.group(2)
            if n not in hdr:
                continue
            raw = m.group(3)
            if '...' in raw:
                abbrev += 1
                continue
            got = sig_of(m.group(1), m.group(2), raw)
            if got not in hdr[n]:
                diffs.append((os.path.relpath(p, ROOT), n, got, sorted(hdr[n])[0]))

print('=== semantic signature mismatches: %d ===' % len(diffs))
for f, n, got, want in diffs:
    print('%s :: %s' % (f, n))
    print('  doc: %s' % got[:120])
    print('  hdr: %s' % want[:120])
print()
print('=== abbreviated (...) prototypes skipped: %d ===' % abbrev)


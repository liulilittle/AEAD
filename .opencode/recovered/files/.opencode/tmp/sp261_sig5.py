#!/usr/bin/env python3
# SP261: semantic signature comparison. Parameter names are removed by
# pattern (an identifier followed by an optional [..] immediately before a
# top-level separator), NOT by positional heuristics.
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

# name followed by optional array brackets, at the end of the parameter
NAME_TAIL = re.compile(r'\b([a-z_][a-z0-9_]*)\s*(?:\[[^\]]*\]\s*)?$')
NAME_TAIL_MID = re.compile(r'\b([a-z_][a-z0-9_]*)\s*(?:\[[^\]]*\]\s*)?(?=,)')


def canon_param(p):
    p = re.sub(r'/\*.*?\*/', ' ', p, flags=re.S)
    p = re.sub(r'\s+', ' ', p).strip()
    # First remove a trailing name (possibly with array suffix).
    p = NAME_TAIL.sub('', p)
    # Then remove a name before a comma (array suffix attached).
    p = NAME_TAIL_MID.sub('', p)
    p = re.sub(r'\b([A-Z][A-Z0-9_]{3,})\b',
               lambda m: str(macros.get(m.group(1), m.group(1))), p)
    p = p.replace(' ,', ',').replace('( ', '(').replace(' )', ')')
    p = re.sub(r'\s+', ' ', p).strip()
    return p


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


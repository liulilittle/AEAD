#!/usr/bin/env python3
# SP261: semantic signature gate -- compares inlined prototypes in docs/api
# against include/aead headers. Handles: parameter names (stripped), array
# sizes (normalised via macro values), array-decay (T x[N] == T *x).
import io, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)

macros = {}
if not os.path.isdir(HDR):
    print('RESULT: FAIL -- header directory %s is missing; the scan is not working' % HDR)
    sys.exit(1)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in re.finditer(r'#define\s+([A-Z][A-Z0-9_]*)\s+\(?\s*(\d+)\s*\)?\s*(?:/\*|$)',
                         t, re.M):
        macros[m.group(1)] = int(m.group(2))

# name followed by optional [..] before a top-level separator
NAME_TAIL = re.compile(r'\b([a-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\]\s*)?$')
NAME_TAIL_MID = re.compile(r'\b([a-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\]\s*)?(?=,)')
ARRAY_PARAM = re.compile(r'^(.*?)(\s*[A-Za-z_][A-Za-z0-9_]*\s*\[[^\]]*\])$')

def canon_param(p):
    p = re.sub(r'/\*.*?\*/', ' ', p, flags=re.S)
    p = re.sub(r'\s+', ' ', p).strip()
    # array-decay first: "const uint8_t x[32]" -> "const uint8_t *".  The
    # declarator's name is part of the array syntax, so it must be rewritten
    # before the name-stripping regexes (which would otherwise eat "uint8_t"
    # as a trailing identifier and leave "const").
    m = ARRAY_PARAM.match(p)
    if m:
        p = m.group(1).strip() + ' *'
        return re.sub(r'\s+', ' ', p).strip()
    p = NAME_TAIL.sub('', p)
    p = NAME_TAIL_MID.sub('', p)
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
if not os.path.isdir(DOCS):
    print('RESULT: FAIL -- docs directory %s is missing; the scan is not '
          'working' % DOCS)
    sys.exit(1)
for fn in sorted(os.listdir(DOCS)):
    if fn.endswith('.en.md'):
        pairs.append((os.path.join(DOCS, fn), os.path.join(DOCS, fn[:-6] + '.zh.md')))

diffs = []
abbrev = 0
compared = 0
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
            compared += 1
            if got not in hdr[n]:
                diffs.append((os.path.relpath(p, ROOT), n, got, sorted(hdr[n])[0]))

print('=== semantic signature mismatches: %d ===' % len(diffs))
for f, n, got, want in diffs:
    print('%s :: %s' % (f, n))
    print('  doc: %s' % got[:120])
    print('  hdr: %s' % want[:120])
print()
print('=== abbreviated (...) prototypes skipped: %d ===' % abbrev)
if compared == 0:
    print('RESULT: FAIL -- zero documented signatures compared; the scan is not working')
    sys.exit(1)
if diffs:
    print('RESULT: FAIL -- %d semantic signature mismatch(es)' % len(diffs))
    sys.exit(1)
print('RESULT: PASS -- all %d documented signature(s) match the headers' % compared)
sys.exit(0)

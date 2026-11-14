#!/usr/bin/env python3
# SP261: semantic signature gate -- compares inlined prototypes in docs/api
# against include/aead headers. Handles: parameter names (stripped), array
# sizes (normalised via macro values), array-decay (T x[N] == T *x).
import io, os, re, sys

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    lines = t.split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
    if not fn.endswith('.h'):
            fence = m.group(1)
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
        macros[m.group(1)] = int(m.group(2))
            yield '\n'.join(body)
# name followed by optional [..] before a top-level separator
NAME_TAIL = re.compile(r'\b([a-z_][a-z0-9_]*)\s*(?:\[[^\]]*\]\s*)?$')
NAME_TAIL_MID = re.compile(r'\b([a-z_][a-z0-9_]*)\s*(?:\[[^\]]*\]\s*)?(?=,)')
ARRAY_PARAM = re.compile(r'^(.*?)(\s*[A-Za-z_][A-Za-z0-9_]*\s*\[[^\]]*\])$')
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)
def canon_param(p):
# A declaration whose return type ends with `*` may have NO space between the
# star and the function name ("const char *aead_foo(...)").  Match those too.
    # Array decay FIRST: "const uint8_t sk_seed[16]" -> "const uint8_t *".
    # The whole "name[size]" is replaced by a pointer; stripping the name
    r'([A-Za-z_][A-Za-z0-9_ ]*\*) *([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
               lambda m: str(macros.get(m.group(1), m.group(1))), p)
    for m in re.finditer(r'#define\s+([A-Z][A-Z0-9_]*)\s+\(?\s*(\d+)\s*\)?\s*(?:/\*|$)',
    # The array suffix survives the name-strip, so match a bare [..] tail
    # (possibly followed by the separator comma) and insert the decayed
        p = p.replace(' ,', ',').replace('( ', '(').replace(' )', ')')
# name followed by optional [..] before a top-level separator
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
NAME_TAIL_MID = re.compile(r'\b([a-z_][a-z0-9_]*)\s*(?:\[[^\]]*\]\s*)?(?=,)')
    for m in re.finditer(r'#define\s+([A-Z][A-Z0-9_]*)\s+\(?\s*(\d+)\s*\)?\s*(?:/\*|$)',
               lambda m: str(macros.get(m.group(1), m.group(1))), p)
    p = p.replace(' ,', ',').replace('( ', '(').replace(' )', ')')
    return re.sub(r'\s+', ' ', p).strip()
    ps = [canon_param(x) for x in params.split(',') if x.strip()]
    return '%s %s(%s)' % (re.sub(r'\s+', ' ', ret).strip(), name, ','.join(ps))
NAME_TAIL_MID = re.compile(r'\b([a-z_][a-z0-9_]*)\s*(?:\[[^\]]*\]\s*)?(?=,)')
ARRAY_PARAM = re.compile(r'^(.*?)(\s*[A-Za-z_][A-Za-z0-9_]*\s*\[[^\]]*\])$')
    return '%s %s(%s)' % (re.sub(r'\s+', ' ', ret).strip(), name, ','.join(ps))
    # name+array together, losing the type.
    m_arr = re.match(r'^(.*?)\b[a-z_][a-z0-9_]*\s*\[[^\]]*\]\s*(,?)$', p)
    p = re.sub(r'/\*.*?\*/', ' ', p, flags=re.S)
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
    # Array decay FIRST: "const uint8_t sk_seed[16]" -> "const uint8_t *".
    # The whole "name[size]" is replaced by a pointer; stripping the name
    # alone would leave the array behind and a later pass would drop the
                               errors='replace').read())
    m_arr = re.match(r'^(.*?)\b[a-z_][a-z0-9_]*\s*\[[^\]]*\]\s*(,?)$', p)
               lambda m: str(macros.get(m.group(1), m.group(1))), p)
    p = p.replace(' ,', ',').replace('( ', '(').replace(' )', ')')
        p = p.replace(' ,', ',').replace('( ', '(').replace(' )', ')')
        pairs.append((os.path.join(DOCS, fn), os.path.join(DOCS, fn[:-6] + '.zh.md')))
for fn in sorted(os.listdir(DOCS)):
    p = NAME_TAIL_MID.sub('', p)
        pairs.append((os.path.join(DOCS, fn), os.path.join(DOCS, fn[:-6] + '.zh.md')))
    return '%s %s(%s)' % (re.sub(r'\s+', ' ', ret).strip(), name, ','.join(ps))
    p = p.replace(' ,', ',').replace('( ', '(').replace(' )', ')')
    return re.sub(r'\s+', ' ', p).strip()
    for p in (en, zh):
        t = io.open(p, encoding='utf-8', errors='replace').read()
        for m in DECL.finditer(t):
    ps = [canon_param(x) for x in params.split(',') if x.strip()]
    return '%s %s(%s)' % (re.sub(r'\s+', ' ', ret).strip(), name, ','.join(ps))
                               errors='replace').read())
        t = io.open(p, encoding='utf-8', errors='replace').read()
        # Only declarations inside fenced code blocks are prototypes; prose
        # sentences match DECL too (a lowercase word before a parenthesis) and
        # would otherwise be reported as ghost functions.
                # The doc inlines a function the header does not declare: a
                # ghost.  Silently skipping it would let a stale doc name
                # survive forever, so FAIL and name the function.
        pairs.append((os.path.join(DOCS, fn), os.path.join(DOCS, fn[:-6] + '.zh.md')))
                # The doc inlines a function the header does not declare: a
                # ghost.  Silently skipping it would let a stale doc name
                # survive forever, so FAIL and name the function.
                diffs.append((os.path.relpath(p, ROOT), n, got, sorted(hdr[n])[0]))
                              sig_of(m.group(1), m.group(2), m.group(3)),
                              '<not declared in any public header>'))
for f, n, got, want in diffs:
for fn in sorted(os.listdir(DOCS)):
    print('  doc: %s' % got[:120])
        pairs.append((os.path.join(DOCS, fn), os.path.join(DOCS, fn[:-6] + '.zh.md')))
        # Only declarations inside fenced code blocks are prototypes; prose
        # sentences match DECL too (a lowercase word before a parenthesis) and
        # would otherwise be reported as ghost functions.
                diffs.append((os.path.relpath(p, ROOT), n, got, sorted(hdr[n])[0]))
            # Strip comments from the block: a declaration that follows a
            # comment on the next line would otherwise be matched with the
            # comment's last word as the function name (the DECL return-type
            # group is non-greedy and starts at the first lowercase word).
            block = strip_comments(block)
        t = io.open(p, encoding='utf-8', errors='replace').read()
        # Only declarations inside fenced code blocks are prototypes; prose
        # sentences match DECL too (a lowercase word before a parenthesis) and
                    # The doc inlines a function the header does not declare:
                    # a ghost.  Silently skipping it would let a stale doc
                    # name survive forever, so FAIL and name the function.
            # comment on the next line would otherwise be matched with the
                                  sig_of(m.group(1), m.group(2), m.group(3)),
            # group is non-greedy and starts at the first lowercase word).
            block = strip_comments(block)
            for m in DECL.finditer(block):
                if '...' in raw:
                if n not in hdr:
                    # The doc inlines a function the header does not declare:
                    # a ghost.  Silently skipping it would let a stale doc
                    # name survive forever, so FAIL and name the function.
                    diffs.append((os.path.relpath(p, ROOT), n, got, sorted(hdr[n])[0]))
                                  sig_of(m.group(1), m.group(2), m.group(3)),
                                  '<not declared in any public header>'))
for f, n, got, want in diffs:
                raw = m.group(3)
    print('  doc: %s' % got[:120])
    print('  hdr: %s' % want[:120])
                    continue
print('=== abbreviated (...) prototypes skipped: %d ===' % abbrev)
                if got not in hdr[n]:
                    diffs.append((os.path.relpath(p, ROOT), n, got, sorted(hdr[n])[0]))
            for m in DECL_STAR.finditer(block):
                n = m.group(2)
                if n not in hdr:
                    diffs.append((os.path.relpath(p, ROOT), n,
                                  sig_of(m.group(1), m.group(2), m.group(3)),
                                  '<not declared in any public header>'))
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
sys.exit(1 if diffs else 0)

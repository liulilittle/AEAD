#!/usr/bin/env python3
# SP264: typedef-alias consistency gate.
#
# Checks every plain `typedef <type> <name>;` inlined in a doc code block:
#   1. the name exists in include/aead/*.h;
#   2. the underlying type matches the header's (whitespace-normalised);
#   3. the en and zh copies are identical.
#
# Plain typedefs are the ctx_owner aliases (`key`, `mode_stream`, ...). They
# carry no body, so the whole contract is the underlying type.
import io, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

# Exclude struct/enum/union bodies: the type part must not contain '{'.
TYPEDEF = re.compile(r'typedef\s+([^;{}]+?)\s+([A-Za-z_][A-Za-z0-9_]*)\s*;', re.S)


def norm(s):
    return re.sub(r'\s+', ' ', strip_comments(s)).strip()


def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]


def typedef_decls(blk):
    return [(m.group(2), norm(m.group(1)))
            for m in TYPEDEF.finditer(blk)]


hdr = {}
if not os.path.isdir(HDR):
    print('RESULT: FAIL -- header directory %s is missing; the scan is not working' % HDR)
    sys.exit(1)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in TYPEDEF.finditer(t):
        hdr.setdefault(m.group(2), set()).add(norm(m.group(1)))

pairs = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if fn.endswith('.en.md'):
            en = os.path.join(dirpath, fn)
            pairs.append((en, os.path.join(dirpath, fn[:-6] + '.zh.md')))

missing = []
type_diffs = []
asym = []
checked = 0

for en, zh in pairs:
    if not os.path.exists(en):
        continue
    te = io.open(en, encoding='utf-8', errors='replace').read()
    tz = io.open(zh, encoding='utf-8', errors='replace').read() if os.path.exists(zh) else ''
    se = [x for b in blocks(te) for x in typedef_decls(b)]
    sz = [x for b in blocks(tz) for x in typedef_decls(b)]
    checked += len(se)

    for rel, decls in ((os.path.relpath(en, ROOT), se),
                       (os.path.relpath(zh, ROOT), sz)):
        for name, typ in decls:
            if name not in hdr:
                missing.append((rel, name))
            elif typ not in hdr[name]:
                type_diffs.append((rel, name, typ, sorted(hdr[name])[0]))

    if se != sz:
        asym.append((os.path.relpath(en, ROOT), se, sz))

print('=== typedef declarations checked: %d ===' % checked)
print('=== names missing from headers: %d ===' % len(missing))
for rel, name in missing:
    print('  %s :: %s' % (rel, name))
print('=== underlying-type mismatches: %d ===' % len(type_diffs))
for rel, name, got, want in type_diffs:
    print('  %s :: %s' % (rel, name))
    print('    doc: %s' % got)
    print('    hdr: %s' % want)
print('=== en/zh asymmetric files: %d ===' % len(asym))
for rel, a, b in asym:
    print('  %s' % rel)

bad = missing or type_diffs or asym
print()
if bad:
    print('RESULT: FAIL -- %d missing, %d type, %d asymmetric'
          % (len(missing), len(type_diffs), len(asym)))
    sys.exit(1)
if checked == 0:
    print('RESULT: FAIL -- zero typedef declarations found in the docs; the scan is not working')
    sys.exit(1)
print('RESULT: PASS -- %d typedef declaration(s) match the headers, en/zh identical'
      % checked)

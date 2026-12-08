#!/usr/bin/env python3
# SP262: struct-definition consistency gate.
#
# Checks, for every `typedef struct ... { ... } name;` inlined in a doc code
# block:
#   1. the name exists in include/aead/*.h;
#   2. the field list matches the header exactly (comments stripped);
#   3. the en and zh copies of the same struct are identical.
#
# A gate that only checked names would be vacuous: the whole value is in the
# fields, which is where a caller's layout assumptions live.
#
# The docs tree is walked recursively.  An earlier version used
# os.listdir(docs), which only ever saw docs/README.en.md: the 16 struct
# declarations under docs/api/ were never compared, and the gate still printed
# PASS with "checked: 0".  A zero-item run is now a failure, so a future move
# of the docs cannot silently switch this gate off again.
import io, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')
MIN_STRUCTS = 1

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

HDR_STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)


def fields_of(body):
    body = strip_comments(body)
    return [re.sub(r'\s+', ' ', f).strip()
            for f in body.split(';') if re.sub(r'\s+', ' ', f).strip()]


def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]


def struct_decls(blk):
    return [(m.group(3), fields_of(m.group(2)))
            for m in HDR_STRUCT.finditer(blk)]


hdr = {}
if not os.path.isdir(HDR):
    print('RESULT: FAIL -- header directory %s is missing; the scan is not working' % HDR)
    sys.exit(1)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in HDR_STRUCT.finditer(t):
        hdr[m.group(3)] = fields_of(m.group(2))

pairs = []
for dirpath, _dirs, files in os.walk(DOCS):
    for fn in sorted(files):
        if fn.endswith('.en.md'):
            en = os.path.join(dirpath, fn)
            pairs.append((en, os.path.join(dirpath, fn[:-6] + '.zh.md')))
pairs.sort()

missing = []
field_diffs = []
asym = []
checked = 0

for en, zh in pairs:
    if not os.path.exists(en):
        continue
    te = io.open(en, encoding='utf-8', errors='replace').read()
    tz = io.open(zh, encoding='utf-8', errors='replace').read() if os.path.exists(zh) else ''
    se = [x for b in blocks(te) for x in struct_decls(b)]
    sz = [x for b in blocks(tz) for x in struct_decls(b)]
    checked += len(se)

    for rel, decls in ((os.path.relpath(en, ROOT), se),
                       (os.path.relpath(zh, ROOT), sz)):
        for name, fields in decls:
            if name not in hdr:
                missing.append((rel, name))
            elif fields != hdr[name]:
                field_diffs.append((rel, name, fields, hdr[name]))

    if se != sz:
        asym.append((os.path.relpath(en, ROOT), se, sz))

print('=== struct declarations checked: %d ===' % checked)
print('=== names missing from headers: %d ===' % len(missing))
for rel, name in missing:
    print('  %s :: %s' % (rel, name))
print('=== field-list mismatches: %d ===' % len(field_diffs))
for rel, name, got, want in field_diffs:
    print('  %s :: %s' % (rel, name))
    print('    doc: %s' % got)
    print('    hdr: %s' % want)
print('=== en/zh asymmetric files: %d ===' % len(asym))
for rel, a, b in asym:
    print('  %s' % rel)
    print('    en: %s' % a)
    print('    zh: %s' % b)

bad = missing or field_diffs or asym or checked < MIN_STRUCTS
print()
if bad:
    print('RESULT: FAIL -- %d missing, %d field, %d asymmetric, %d checked'
          % (len(missing), len(field_diffs), len(asym), checked))
    sys.exit(1)
print('RESULT: PASS -- %d struct declaration(s) match the headers, en/zh identical'
      % checked)

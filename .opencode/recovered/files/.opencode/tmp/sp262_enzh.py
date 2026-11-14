#!/usr/bin/env python3
# SP262: check en/zh struct blocks are identical (code only) and count fields.
import io, os, re

ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs/api')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

HDR_STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

def fields_of(body):
    body = strip_comments(body)
    return [re.sub(r'\s+', ' ', f).strip() for f in body.split(';') if re.sub(r'\s+', ' ', f).strip()]

def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]

def struct_decls(blk):
    return [(m.group(3), fields_of(m.group(2))) for m in HDR_STRUCT.finditer(blk)]

pairs = []
for fn in sorted(os.listdir(DOCS)):
    if fn.endswith('.en.md'):
        pairs.append((fn, os.path.join(DOCS, fn), os.path.join(DOCS, fn[:-6] + '.zh.md')))

total = 0
asym = 0
for name, en, zh in pairs:
    if not os.path.exists(zh):
        continue
    te = io.open(en, encoding='utf-8', errors='replace').read()
    tz = io.open(zh, encoding='utf-8', errors='replace').read()
    se = [struct_decls(b) for b in blocks(te)]
    sz = [struct_decls(b) for b in blocks(tz)]
    fe = [x for sub in se for x in sub]
    fz = [x for sub in sz for x in sub]
    total += len(fe)
    if fe != fz:
        asym += 1
        print('=== ASYMMETRIC: %s ===' % name)
        print('  en: %s' % fe[:3])
        print('  zh: %s' % fz[:3])

print('=== total struct decls (en side): %d ===' % total)
print('=== en/zh asymmetric files: %d ===' % asym)


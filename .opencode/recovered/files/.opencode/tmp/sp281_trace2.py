#!/usr/bin/env python3
# SP281: why does the gate see 1 enum when en has 1 and zh has 0?
import io, os, re
ROOT = '/mnt/f/AEAD/.opencode/tmp/sp281-selftest'
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]
te = io.open(os.path.join(ROOT, 'docs/api/x.en.md'), encoding='utf-8').read()
tz = io.open(os.path.join(ROOT, 'docs/api/x.zh.md'), encoding='utf-8').read()
se = [x for b in blocks(te) for x in [(m.group(3),) for m in ENUM.finditer(b)]]
sz = [x for b in blocks(tz) for x in [(m.group(3),) for m in ENUM.finditer(b)]]
print('se:', se)
print('sz:', sz)
print('se != sz:', se != sz)


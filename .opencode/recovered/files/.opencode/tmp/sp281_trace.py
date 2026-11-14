#!/usr/bin/env python3
# SP281: trace the gate on the step-5 fixture.
import io, os, re
ROOT = '/mnt/f/AEAD/.opencode/tmp/sp281-selftest'
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]
for lang in ('en', 'zh'):
    t = io.open(os.path.join(ROOT, 'docs/api/x.%s.md' % lang), encoding='utf-8').read()
    for i, b in enumerate(blocks(t)):
        for m in ENUM.finditer(b):
            print('%s block %d: %s' % (lang, i, m.group(3)))


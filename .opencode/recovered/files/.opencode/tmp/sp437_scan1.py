#!/usr/bin/env python3
# SP437: locate aead_backend_compiled, aead_ops_for, poison hook.
import io, os, re
ROOT = '/mnt/f/AEAD'

files = {
    'src/core/aead_dispatch.c': None,
    'src/core/aead_backend_hooks.c': None,
    'src/core/aead_core.c': None,
    'src/core/aead_cpu.c': None,
}
for f in files:
    p = os.path.join(ROOT, f)
    if os.path.exists(p):
        files[f] = io.open(p, encoding='utf-8', errors='replace').read()

def extract(fn, src):
    m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, src)
    if not m:
        return None
    start = m.start()
    brace = src.index('{', start)
    depth = 0
    for i in range(brace, len(src)):
        if src[i] == '{':
            depth += 1
        elif src[i] == '}':
            depth -= 1
            if depth == 0:
                end = i + 1
                break
    return src[start:end]

targets = ['aead_backend_compiled', 'aead_ops_for', 'aead_backend_poison_armed',
           'aead_backend_force_poison', 'aead_backend_forced', 'aead_cpu_env_status',
           'g_backend_tables', 'AEAD_POISON_BACKEND_ID']

for f, src in files.items():
    if not src:
        continue
    for t in targets:
        if t in src:
            # find definition or first use
            if re.search(r'\b%s\s*\([^)]*\)\s*\{' % t, src):
                body = extract(t, src)
                print('=== %s in %s (%d lines) ===' % (t, f, body.count('\n') + 1))
                print(body[:1500])
                print()
            else:
                # print first few occurrences
                lines = [l for l in src.splitlines() if t in l][:5]
                print('=== %s in %s (uses) ===' % (t, f))
                for l in lines:
                    print('  %s' % l.strip())
                print()


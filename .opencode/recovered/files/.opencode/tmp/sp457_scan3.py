#!/usr/bin/env python3
# SP457c: check where aead_keccak_f1600 is referenced and how SHA-3 sponge is used.
import io, os, re
ROOT = '/mnt/f/AEAD'
target = 'aead_keccak_f1600'
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    dirs[:] = [d for d in dirs if d not in {'.opencode', 'build', '.git'}]
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if target in s:
            print('reference in %s' % p.replace(ROOT + '/', ''))
            for m in re.finditer(target, s):
                idx = m.start()
                line = s[:idx].count('\n') + 1
                print('  line %d: %s' % (line, s[max(0, idx-60):idx+60].replace('\n', ' ')))


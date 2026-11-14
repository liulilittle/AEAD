#!/usr/bin/env python3
# SP445c: find AEAD_CPU_ARCH_* macro definitions (may be in CMake or headers).
import io, os, re
ROOT = '/mnt/f/AEAD'
SKIP = {'.opencode', 'build', '.git'}

for base in ['include', 'src', 'cmake', 'CMakeLists.txt']:
    if os.path.isfile(os.path.join(ROOT, base)):
        continue
    if not os.path.isdir(os.path.join(ROOT, base)):
        continue
    for root, dirs, files in os.walk(os.path.join(ROOT, base)):
        dirs[:] = [d for d in dirs if d not in SKIP]
        for f in files:
            if not (f.endswith(('.h', '.c', '.cmake', '.txt'))):
                continue
            p = os.path.join(root, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            for mm in re.finditer(r'AEAD_CPU_ARCH_\w+', s):
                line = s[max(0, mm.start() - 40):mm.end() + 40].replace('\n', ' ')
                print('%s: ...%s...' % (p.replace(ROOT + '/', ''), line.strip()))
                break  # one per file


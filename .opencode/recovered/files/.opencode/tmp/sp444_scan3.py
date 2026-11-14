#!/usr/bin/env python3
# SP444c: read hooks file globals + use-count accessors in aead_cpu.h.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_backend_hooks.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
# print non-function parts (globals, comments, includes)
print('=== hooks file (non-function) ===')
for line in s.splitlines():
    if not line.strip().startswith(('void ', 'int ', 'aead_status ', 'static ', 'unsigned ', 'uint')):
        print(line)

print()
# use count accessors
for hp in ['src/core/aead_cpu.h', 'include/aead/aead_cpu.h']:
    fp = os.path.join(ROOT, hp)
    if not os.path.exists(fp):
        continue
    hs = io.open(fp, encoding='utf-8', errors='replace').read()
    if 'use_count' in hs or 'note_use' in hs:
        print('=== %s ===' % hp)
        for mm in re.finditer(r'(?:uint\d+_t|unsigned|void|int|aead_status)\s+(aead_backend_use_\w+)\s*\([^)]*\)\s*\{', hs):
            fn = mm.group(1)
            start = mm.start()
            brace = hs.index('{', start)
            depth = 0
            for i in range(brace, len(hs)):
                if hs[i] == '{':
                    depth += 1
                elif hs[i] == '}':
                    depth -= 1
                    if depth == 0:
                        end = i + 1
                        break
            print('--- %s ---' % fn)
            print(hs[start:end])
            print()


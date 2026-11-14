#!/usr/bin/env python3
# SP290: (a) 'examples/' is NOT scanned by all_text() -- a macro used only in
# examples/ would be reported as unused (false positive).
# (b) the ROOT listing shows stray directories 'Testing', 'W=-std=...', 'cd',
# 'cp' -- likely artifacts of a botched shell command.  Check them.
import os
ROOT = '/mnt/f/AEAD'
for d in ('Testing', 'cd', 'cp'):
    p = os.path.join(ROOT, d)
    if os.path.isdir(p):
        print('=== %s ===' % d)
        for fn in sorted(os.listdir(p))[:10]:
            print('  ' + fn)
# the 'W=-std=...' entry is a FILE (a stray redirect), not a dir
p = os.path.join(ROOT, 'W=-std=c99 -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wsign-conversion -Wcast-align -Wstrict-prototypes -Wmissing-prototypes -I..')
print('stray file exists:', os.path.exists(p), 'isfile:', os.path.isfile(p))


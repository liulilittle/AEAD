#!/usr/bin/env python3
# SP414c: find the macro definitions by scanning all headers.
import io, os, re
ROOT = '/mnt/f/AEAD'
for base in ['include', 'src']:
    for root, dirs, files in os.walk(os.path.join(ROOT, base)):
        for f in files:
            if not f.endswith('.h'):
                continue
            p = os.path.join(root, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            for name in ['AEAD_BACKEND_TABLE_LEN', 'AEAD_BACKEND_COUNT']:
                for m in re.finditer(r'#define\s+%s\s+([^/\n]+)' % name, s):
                    print('%s = %s  (%s)' % (name, m.group(1).strip(), p.replace(ROOT + '/', '')))


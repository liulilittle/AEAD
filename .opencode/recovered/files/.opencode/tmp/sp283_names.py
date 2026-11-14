#!/usr/bin/env python3
# SP283: are the multi-line declarations duplicates of single-line ones?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;')

single_names = set()
multi_names = set()
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    txt = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    lines = txt.splitlines()
    for line in lines:
        if 'AEAD_API' not in line:
            continue
        m = DECL.match(line)
        if m:
            single_names.add(m.group(1))
        else:
            # Extract the function name from a multi-line declaration.
            mm = re.search(r'\b([a-z_][a-z0-9_]*)\s*\(', line)
            if mm:
                multi_names.add(mm.group(1))

print('single-line names: %d' % len(single_names))
print('multi-line names: %d' % len(multi_names))
print('multi-line names ALSO in single-line: %d' % len(multi_names & single_names))
print('multi-line names NOT in single-line: %d' % len(multi_names - single_names))
print('sample not-in-single:', sorted(multi_names - single_names)[:10])


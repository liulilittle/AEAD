#!/usr/bin/env python3
# SP324: check whether suite STATUS actually BLOCKS suite selection, or is
# only a report. Find callers of aead_tls_suite_status.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== callers of aead_tls_suite_status ===')
for base in ['src', 'tests']:
    for p in glob.glob(os.path.join(ROOT, base, '**/*.c'), recursive=True) + \
             glob.glob(os.path.join(ROOT, base, '**/*.h'), recursive=True):
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'aead_tls_suite_status\s*\(', s):
            i = m.start()
            # get the enclosing function name
            ctx = s[max(0, i - 2000):i]
            funcs = re.findall(r'^(?:static\s+)?[a-zA-Z_][\w\s\*]*\b(\w+)\s*\(', ctx, re.M)
            caller = funcs[-1] if funcs else '?'
            print('  %-44s caller=%s' % (os.path.relpath(p, ROOT), caller))


#!/usr/bin/env python3
# SP334: is there any producer for .opencode/tmp/aead-docs?  Any downloader?
import io, os, glob, re
ROOT = '/mnt/f/AEAD'
for pat in ['scripts/**/*', 'tests/vectors/**/*', '.opencode/*.md',
            '.opencode/tmp/*.py', '.opencode/tmp/*.sh']:
    for p in glob.glob(os.path.join(ROOT, pat), recursive=True):
        if not os.path.isfile(p):
            continue
        try:
            s = io.open(p, encoding='utf-8', errors='replace').read()
        except Exception:
            continue
        if 'aead-docs' in s or 'AEAD_DOCS' in s:
            print('  ' + os.path.relpath(p, ROOT))


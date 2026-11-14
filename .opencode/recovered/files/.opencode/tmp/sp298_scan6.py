#!/usr/bin/env python3
# SP298: the "non-member" hits are the gate's own drift candidates?  But the
# gate PASSes.  The reason: those tokens are on MEMBER lines (with trailing
# comments), which are in member_lines and skipped.  My probe is naive.
# Verify: the gate skips lines whose ln is in member_lines.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-enum-comments.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
text = io.open(os.path.join(HDR, 'aead_tls.h'), encoding='utf-8', errors='replace').read()
for m in g.ENUM.finditer(text):
    if m.group(3) != 'aead_tls_status':
        continue
    body = m.group(2)
    lines = body.splitlines()
    for ln, line in enumerate(lines):
        s = line.strip()
        if 'NOT_A_CIPHER' in s:
            print('%4d: %s' % (ln, s[:80]))


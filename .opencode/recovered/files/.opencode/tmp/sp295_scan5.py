#!/usr/bin/env python3
# SP295: 3 continuation lines contain commas.  The gate's split_members() is
# called PER LINE with no in_comment state, so a line inside a multi-line
# comment that contains a comma is split into parts.  Do those parts match
# MEMBER and get miscounted?
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-enum-comments.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
text = io.open(os.path.join(HDR, 'aead_x509.h'), encoding='utf-8', errors='replace').read()
for m in g.ENUM.finditer(text):
    if m.group(3) not in ('aead_x509_sig_alg', 'aead_x509_key_type'):
        continue
    body = m.group(2)
    print('=== %s ===' % m.group(3))
    for i, line in enumerate(body.splitlines()):
        s = line.strip()
        if not s or s.startswith('/*') or s.startswith('*'):
            # the gate SKIPS lines starting with /* or * -- check
            continue
        parts = g.split_members(line)
        for p in parts:
            mm = g.MEMBER.match(p)
            if mm:
                print('  line %d: part %r -> MEMBER name=%s' % (i, p.strip()[:40], mm.group('name')))


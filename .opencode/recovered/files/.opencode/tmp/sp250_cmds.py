#!/usr/bin/env python3
# SP250: extract every shell command from README.md and docs/*.md, so we can
# compare the documented build/test commands against each other.
import os, re, io

ROOT = '/mnt/f/AEAD'

targets = [os.path.join(ROOT, 'README.md')]
for f in sorted(os.listdir(os.path.join(ROOT, 'docs'))):
    if f.endswith('.md'):
        targets.append(os.path.join(ROOT, 'docs', f))

# A shell command line: starts with cmake/ninja/ctest/bash/scripts/... or a
# continuation.  We collect the literal text of each fenced bash/sh block.
for t in targets:
    rel = os.path.relpath(t, ROOT)
    txt = io.open(t, encoding='utf-8', errors='replace').read()
    blocks = []
    lines = txt.split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
        if m:
            fence, info = m.group(1), m.group(2).lower()
            body = []
            i += 1
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
                i += 1
            blocks.append((info, body))
        i += 1
    shell = [(info, b) for info, b in blocks if info in ('bash', 'sh', 'shell', 'console', '')]
    print('=== %s : %d blocks, %d shell-ish ===' % (rel, len(blocks), len(shell)))
    for info, b in shell:
        # only show blocks that contain a build/test command
        joined = '\n'.join(b)
        if re.search(r'\b(cmake|ninja|ctest|make|bash)\b', joined):
            print('  --- block info=%r (%d lines) ---' % (info, len(b)))
            for ln in b[:8]:
                print('    ' + ln[:90])
            if len(b) > 8:
                print('    ... (%d more)' % (len(b) - 8))


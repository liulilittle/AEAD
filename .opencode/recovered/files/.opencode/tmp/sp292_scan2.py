#!/usr/bin/env python3
# SP292: 16 Usage blocks have flags on continuation lines.  Does
# usage_declared_args() read only the first line, missing them?  Check what
# the gate's Pass 1 actually verifies for these scripts.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-args.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import os
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')
for fn in sorted(os.listdir(SCRIPTS)):
    if not fn.endswith('.sh'):
        continue
    p = os.path.join(SCRIPTS, fn)
    disp = g.dispatcher(p)
    if disp is None:
        continue
    declared, found = g.usage_declared_args(p)
    if not found:
        continue
    # read the full usage block
    txt = open(p, encoding='utf-8', errors='replace').read()
    lines = txt.splitlines()
    for i, line in enumerate(lines):
        if line.startswith('# Usage:') or line.startswith('#  Usage:'):
            block = []
            for j in range(i, min(i + 6, len(lines))):
                block.append(lines[j])
            break
    else:
        block = []
    # count flags in the block
    block_flags = set()
    for b in block:
        for tok in b.split():
            tok = tok.strip('[]().,')
            if tok.startswith('--'):
                block_flags.add(tok.split('=')[0])
    if set(declared) != block_flags:
        print('%s: gate=%s block=%s' % (fn, sorted(declared), sorted(block_flags)))


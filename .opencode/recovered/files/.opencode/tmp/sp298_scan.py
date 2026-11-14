#!/usr/bin/env python3
# SP298: check-doc-macro-values.py's doc_blocks() only matches ``` or ~~~
# fences with the info string on the SAME line.  Does any doc use a fence with
# a language that the gate's `info.lower() not in ('c','cpp','h','')` filter
# excludes but still contains #define?
import io, os, re
ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
info_strings = set()
for f in sorted(os.listdir(D)):
    if not f.endswith('.md'):
        continue
    lines = io.open(os.path.join(D, f), encoding='utf-8', errors='replace').read().split('\n')
    for line in lines:
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', line)
        if m:
            info_strings.add(m.group(2))
print('=== fence info strings in docs/api: %s ===' % sorted(info_strings))
# which contain #define?
for f in sorted(os.listdir(D)):
    if not f.endswith('.md'):
        continue
    lines = io.open(os.path.join(D, f), encoding='utf-8', errors='replace').read().split('\n')
    in_block = False
    info = None
    for i, line in enumerate(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', line)
        if m and not in_block:
            in_block = True
            info = m.group(2)
            body = []
            continue
        if in_block and re.match(r'^\s*(```|~~~)\s*$', line):
            in_block = False
            if '#define' in '\n'.join(body) and info.lower() not in ('c', 'cpp', 'h', ''):
                print('%s :: info=%r :: contains #define' % (f, info))
            continue
        if in_block:
            body.append(line)


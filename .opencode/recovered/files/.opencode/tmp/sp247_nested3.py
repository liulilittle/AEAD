#!/usr/bin/env python3
import os, subprocess

ROOT = '/mnt/f/AEAD'
# Confirm the new glob pattern reaches the four real nested trees, and that the
# empty/build exclusion removes them.
pat = os.path.join(ROOT, 'build', '*', 'empty', 'build') + os.sep
hits = []
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build')):
    if os.path.basename(dirpath) == 'build' and dirpath.endswith('empty/build'):
        rel = os.path.relpath(dirpath, ROOT) + '/'
        if rel.startswith('build/'):
            hits.append(rel)
print('=== nested empty/build dirs under build/ ===')
for h in sorted(hits):
    print('  ' + h)
print('count=%d' % len(hits))


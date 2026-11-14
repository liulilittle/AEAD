#!/usr/bin/env python3
# SP301: check-doc-snippets.sh globs docs/snippets/snippet_* -- are there
# snippet-like files in OTHER dirs (docs/guide/, docs/build/) that are never
# compiled?  Also: does the glob miss files without the snippet_ prefix?
import io, os, glob
ROOT = '/mnt/f/AEAD'
print('=== docs/snippets/ contents ===')
d = os.path.join(ROOT, 'docs/snippets')
if os.path.isdir(d):
    for f in sorted(os.listdir(d)):
        print('  ' + f)
else:
    print('  (no such dir)')
print()
print('=== .c/.cpp files under docs/ (all) ===')
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'docs')):
    for f in sorted(filenames):
        if f.endswith(('.c', '.cpp')):
            print('  ' + os.path.relpath(os.path.join(dirpath, f), ROOT))
print()
print('=== snippet_* glob matches ===')
for p in sorted(glob.glob(os.path.join(d, 'snippet_*'))):
    print('  ' + os.path.basename(p))


#!/usr/bin/env python3
# SP294: check-doc-commands.py blind spots:
#  (1) documented_files() only scans README.md and docs/*.md -- does it miss
#      docs/api/*.md and docs/guide/*.md?
#  (2) known_targets() reads build/wsl-release-native/build.ninja -- a
#      Makefiles tree (not ninja) would have no build.ninja.
#  (3) The --target regex captures multiple tokens; a target followed by
#      another flag (--target) is consumed as a target name.
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
# (1) which docs files exist vs scanned
scanned = ['README.md'] + [os.path.join('docs', f) for f in sorted(os.listdir(DOCS)) if f.endswith('.md')]
all_md = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in sorted(filenames):
        if fn.endswith('.md'):
            all_md.append(os.path.relpath(os.path.join(dirpath, fn), ROOT))
missing = sorted(set(all_md) - set(scanned))
print('=== docs .md files NOT scanned: %d ===' % len(missing))
for m in missing[:15]:
    print('  ' + m)


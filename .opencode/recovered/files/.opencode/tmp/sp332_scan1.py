#!/usr/bin/env python3
# SP332: find scripts not referenced by build-all.sh or check-doc-gates.sh.
import io, os, glob, re
ROOT = '/mnt/f/AEAD'
# collect all scripts
scripts = []
for p in glob.glob(os.path.join(ROOT, 'scripts', '**', '*'), recursive=True):
    if os.path.isfile(p) and p.endswith(('.sh', '.py')):
        scripts.append(os.path.relpath(p, ROOT))
# collect reference corpus
corpus = []
for pat in ['scripts/build-all.sh', 'scripts/check-doc-gates.sh',
            'scripts/check-tree-coverage.sh']:
    p = os.path.join(ROOT, pat)
    if os.path.isfile(p):
        corpus.append(io.open(p, encoding='utf-8', errors='replace').read())
# also include all scripts' content as reference (a script may call another)
all_script_text = []
for p in glob.glob(os.path.join(ROOT, 'scripts', '**', '*.sh'), recursive=True):
    all_script_text.append(io.open(p, encoding='utf-8', errors='replace').read())
all_script_text.append(io.open(os.path.join(ROOT, 'scripts/build-all.sh'), encoding='utf-8', errors='replace').read())
ref = '\n'.join(corpus + all_script_text)

orphans = []
for s in sorted(scripts):
    base = os.path.basename(s)
    # strip extension for reference matching
    stem = base.rsplit('.', 1)[0]
    if stem in ref:
        continue
    orphans.append(s)
print('total scripts: %d' % len(scripts))
print('orphans (not referenced by any script): %d' % len(orphans))
for o in orphans:
    print('  ' + o)


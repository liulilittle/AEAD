#!/usr/bin/env python3
# SP294: 4 commands in unscanned docs (docs/guide/).  Are they real defects?
#  - bench_digest: does the target exist in the configured tree?
#  - scripts/build-wsl.sh: does the script exist?
import os, io, re
ROOT = '/mnt/f/AEAD'
# script exists?
print('build-wsl.sh exists:', os.path.isfile(os.path.join(ROOT, 'scripts/build-wsl.sh')))
# target exists?
ninja = os.path.join(ROOT, 'build/wsl-release-native/build.ninja')
known = set()
if os.path.isfile(ninja):
    txt = io.open(ninja, encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'^build\s+([^\s:]+):', txt, re.M):
        known.add(os.path.basename(m.group(1)))
print('bench_digest in tree:', 'bench_digest' in known)
print('ninja tree configured:', os.path.isfile(ninja))


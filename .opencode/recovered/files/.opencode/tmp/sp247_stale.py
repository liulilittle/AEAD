#!/usr/bin/env python3
# SP247: the 22 dirs under build/ that the glob picks up but that lack
# CMakeCache/CTestTestfile. Are any of them stale build trees whose tests
# are actually registered somewhere deeper (i.e. a real blind spot)?
import os, re

ROOT = '/mnt/f/AEAD'
B = os.path.join(ROOT, 'build')
suspect = ['build/_evidence', 'build/aead-perf-usability', 'build/isa-dead',
           'build/perf-floor-gate', 'build/qemu-backend-verify', 'build/qemu-smoke',
           'build/scanner-capability', 'build/sp237-logs', 'build/verify-isa-flags',
           'build/verify-isa-flags-sp213', 'build/verify-isa-flags-sp213-clang',
           'build/verify-isa-flags-sp214', 'build/wt-salvage']

for t in suspect:
    p = os.path.join(ROOT, t)
    if not os.path.isdir(p):
        continue
    hits = []
    for dirpath, dirnames, filenames in os.walk(p):
        dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', 'Testing')]
        if 'CTestTestfile.cmake' in filenames:
            hits.append(os.path.relpath(dirpath, ROOT))
    nfiles = sum(len(f) for _, _, f in os.walk(p))
    print('%-34s files=%-5d ctest_files=%s' % (t, nfiles, hits if hits else 'NONE'))


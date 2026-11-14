#!/usr/bin/env python3
import os, re

ROOT = '/mnt/f/AEAD'
for t in ['build/verify-isa-flags', 'build/verify-isa-flags-sp213',
          'build/verify-isa-flags-sp213-clang', 'build/verify-isa-flags-sp214']:
    nested = os.path.join(ROOT, t, 'empty/build')
    # count add_test in the nested CTestTestfile.cmake files
    total = 0
    for dirpath, dirnames, filenames in os.walk(nested):
        if 'CTestTestfile.cmake' in filenames:
            txt = open(os.path.join(dirpath, 'CTestTestfile.cmake'), errors='replace').read()
            total += len(re.findall(r'^\s*add_test\s*\(', txt, re.M))
    # confirm the fixture's own log
    cfg = os.path.join(ROOT, t, 'empty/configure.log')
    has_placeholder = False
    if os.path.isfile(cfg):
        c = open(cfg, errors='replace').read()
        has_placeholder = 'no sources found' in c or 'placeholder' in c
    print('%-34s registered_tests=%-4d configure.log_placeholder=%s' %
          (t, total, has_placeholder))


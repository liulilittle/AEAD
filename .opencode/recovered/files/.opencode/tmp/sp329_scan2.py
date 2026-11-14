#!/usr/bin/env python3
# SP329: inspect test_constant_time.c Welch t-test implementation.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'tests/modes/test_constant_time.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
lines = s.splitlines()
print('total lines: %d' % len(lines))
# find key stats: t-test, threshold, samples, load check
for i, l in enumerate(lines, 1):
    if re.search(r'(t_test|welch|threshold|alpha|n_samples|samples|reps|iterations|load|quiet)', l, re.I):
        print('  %4d: %s' % (i, l.strip()[:110]))


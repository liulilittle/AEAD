#!/usr/bin/env python3
# SP328: check whether the async-usability tree's ctest is stuck on pq_slhdsa.
import io, os
p = '/mnt/f/AEAD/build/async-usability/Testing/Temporary/LastTest.log'
s = io.open(p, encoding='utf-8', errors='replace').read()
lines = s.strip().splitlines()
print('LastTest.log lines: %d' % len(lines))
# find pq_slhdsa
for i, l in enumerate(lines):
    if 'pq_slhdsa' in l:
        for j in range(i, min(i + 6, len(lines))):
            print('  ' + lines[j][:110])
        break


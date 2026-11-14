#!/usr/bin/env python3
# SP287: inspect the SLH-DSA enum body to see the multi-member lines.
import io
p = '/mnt/f/AEAD/include/aead/aead_pq_slhdsa.h'
text = io.open(p, encoding='utf-8', errors='replace').read()
lines = text.splitlines()
for i, line in enumerate(lines):
    if 'AEAD_PQ_SLHDSA_SHA2_128S' in line:
        for k in range(max(0, i - 3), min(len(lines), i + 12)):
            print('%5d: %s' % (k + 1, lines[k][:100]))
        break


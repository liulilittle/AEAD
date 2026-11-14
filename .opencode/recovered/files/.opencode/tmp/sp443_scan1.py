#!/usr/bin/env python3
# SP443: extract aead_atomic_* inline functions.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_atomic.h')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('=== file size: %d bytes ===' % len(s))
print()
print(s)


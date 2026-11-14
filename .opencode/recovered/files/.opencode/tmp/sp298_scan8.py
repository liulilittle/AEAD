#!/usr/bin/env python3
# SP298: aead_keywrap.h line 46 is preceded by a directive.  Inspect.
import io
p = '/mnt/f/AEAD/include/aead/aead_keywrap.h'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
for i in range(36, 52):
    print('%4d: %s' % (i + 1, lines[i][:90]))


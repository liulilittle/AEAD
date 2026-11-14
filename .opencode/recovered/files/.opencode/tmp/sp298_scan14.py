#!/usr/bin/env python3
# SP298: the 6 declarations are NOT reported uncovered -> the gate DOES cover
# them.  Why?  Because the comment is directly above the #define (no blank
# line) in most cases; my probe's "blank above #define" test was wrong.
# Check one case: aead_aead.h line 343.
import io
p = '/mnt/f/AEAD/include/aead/aead_aead.h'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
for i in range(336, 346):
    print('%4d: %s' % (i + 1, lines[i][:90]))


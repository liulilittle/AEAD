#!/usr/bin/env python3
# SP296: aead_modes.h line 158 is preceded by a #define.  Does the gate's
# walk-back handle it?  The #define-run rule (SP284) skips a contiguous
# #define run when the comment is directly above.  Check the context.
import io
p = '/mnt/f/AEAD/include/aead/aead_modes.h'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
for i in range(150, 165):
    print('%4d: %s' % (i + 1, lines[i][:90]))


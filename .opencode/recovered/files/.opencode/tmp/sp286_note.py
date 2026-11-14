#!/usr/bin/env python3
# SP286: inspect what the walk-back returns for the aead_internal.h inline
# functions that ARE matched (the 20), to see if it overreaches across the
# bodies of the MISSED functions.
import io, os, re
ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')
INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)

# For aead_bswap64 (line 178 in aead_internal.h): its walk-back stops at 177
# (the '*/' of the endian-helper comment).  But between 109 (aead_hdr_valid)
# and 178 there are 56 missed inline functions + comments.  The walk-back
# from 178 stops at 177 -- correct.  But what about the walk-back from 109?
# It stops at 108.  So no overreach.  The MISSED functions are simply not
# counted at all (total=20 instead of 76).
print('gate total: 20 (only same-line-brace inline functions)')
print('true total: 20 + 39 (brace-next-line) + 17 (sig-continues) = 76')


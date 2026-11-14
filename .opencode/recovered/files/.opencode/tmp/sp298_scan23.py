#!/usr/bin/env python3
# SP298: 4 "rejected" hits.  The values have a trailing quote (from a Python
# string literal in the doc) -- e.g. "--clean'" and "smoke" (a positional
# literal).  Are these REAL doc defects or artifacts of the doc's quoting?
# Inspect VERIFICATION_BUILD.md.
import io
p = '/mnt/f/AEAD/docs/build/VERIFICATION_BUILD.md'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
for i, line in enumerate(lines):
    if './scripts/' in line:
        print('%4d: %s' % (i + 1, line[:110]))


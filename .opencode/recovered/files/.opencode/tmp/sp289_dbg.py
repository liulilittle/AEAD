#!/usr/bin/env python3
# SP289: aead_aead.h has a typedef whose type part is comment text.
# The gate applies strip_comments to the header text, so this should be
# removed.  But the match shows comment text -- meaning strip_comments did
# NOT remove it.  Why?
import io, re
p = '/mnt/f/AEAD/include/aead/aead_aead.h'
t = io.open(p, encoding='utf-8', errors='replace').read()
# find the bytes typedef
i = t.find('typedef')
while i >= 0:
    if 'bytes' in t[i:i+200]:
        print(repr(t[i-200:i+200]))
        break
    i = t.find('typedef', i + 1)


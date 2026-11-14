#!/usr/bin/env python3
# SP308: find the ct_eq definition in aead_internal.h.
import io, re
p = '/mnt/f/AEAD/src/core/aead_internal.h'
s = io.open(p, encoding='utf-8', errors='replace').read()
i = s.find('ct_eq')
print(s[max(0, i - 200):i + 600])


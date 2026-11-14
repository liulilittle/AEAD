#!/usr/bin/env python3
import io, os
p = '/mnt/f/AEAD/src/core/aead_core.c'
s = io.open(p, encoding='utf-8', errors='replace').read()
i = s.find('int aead_ct_memcmp')
print(s[i:i + 800])


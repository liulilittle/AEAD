#!/usr/bin/env python3
# SP312: find the modes test file that tests pkcs7 helpers.
import io, os
p = '/mnt/f/AEAD/tests/modes/test_modes.c'
s = io.open(p, encoding='utf-8', errors='replace').read()
i = s.find('modes_pkcs7_helpers')
print(s[i:i + 1200])


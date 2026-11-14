#!/usr/bin/env python3
# SP312: inspect the pkcs7_fill fixture -- does it drive diff to 2^30?
import io, os
p = '/mnt/f/AEAD/tests/modes/test_constant_time.c'
s = io.open(p, encoding='utf-8', errors='replace').read()
i = s.find('static void pkcs7_fill')
print(s[i:i + 900])


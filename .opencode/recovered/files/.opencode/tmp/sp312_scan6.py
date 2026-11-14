#!/usr/bin/env python3
# SP312: find where g_pad_img is INITIALISED (the actual byte values).
import io, os
p = '/mnt/f/AEAD/tests/modes/test_constant_time.c'
s = io.open(p, encoding='utf-8', errors='replace').read()
import re
for m in re.finditer(r'g_pad_img\[', s):
    i = m.start()
    print('--- at %d ---' % i)
    print(s[max(0, i - 200):i + 400])
    print()


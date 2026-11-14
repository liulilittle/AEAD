#!/usr/bin/env python3
# SP312: find the initialiser of g_pad_img (search for 0x assignment).
import io, os, re
p = '/mnt/f/AEAD/tests/modes/test_constant_time.c'
s = io.open(p, encoding='utf-8', errors='replace').read()
for m in re.finditer(r'g_pad_img\s*\[[^\]]*\]\s*\[[^\]]*\]\s*=', s):
    i = m.start()
    print('--- at %d ---' % i)
    print(s[max(0, i - 100):i + 500])
    print()
# also look for a loop that fills it
for m in re.finditer(r'g_pad_img', s):
    i = m.start()
    ctx = s[max(0, i - 60):i + 80]
    if '=' in ctx and 'static' not in ctx:
        print('--- assign at %d ---' % i)
        print(ctx)
        print()


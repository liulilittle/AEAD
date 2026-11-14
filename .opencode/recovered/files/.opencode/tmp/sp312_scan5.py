#!/usr/bin/env python3
# SP312: find g_pad_img -- the fixture data. Does it contain byte 0x40 at the
# position that sets diff bit 30?
import io, os, re
p = '/mnt/f/AEAD/tests/modes/test_constant_time.c'
s = io.open(p, encoding='utf-8', errors='replace').read()
i = s.find('g_pad_img')
print(s[max(0, i - 100):i + 1200])


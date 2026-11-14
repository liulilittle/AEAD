#!/usr/bin/env python3
# SP312: inspect aead_stream.c's use of aead_ct_is_zero_u32 and its diff
# construction -- is it byte-wise OR (0..0xFF) or word-wise (up to 2^32-1)?
import io, os
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/modes/aead_stream.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
i = s.find('aead_ct_is_zero_u32')
print('=== context around aead_ct_is_zero_u32 ===')
print(s[max(0, i - 900):i + 300])


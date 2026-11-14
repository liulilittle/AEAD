#!/usr/bin/env python3
# SP266: does AEAD_CCM_MAX_BYTES_FOR_L guard L outside 2..8?
import io, os

ROOT = '/mnt/f/AEAD'
t = io.open(os.path.join(ROOT, 'include/aead/aead_aead.h'), encoding='utf-8',
           errors='replace').read()
i = t.find('AEAD_CCM_MAX_BYTES_FOR_L')
print(t[max(0, i - 600):i + 260])


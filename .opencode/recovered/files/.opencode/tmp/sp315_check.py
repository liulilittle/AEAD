#!/usr/bin/env python3
import io
s = io.open('/mnt/f/AEAD/src/aead/aead_common.c', encoding='utf-8', newline='').read()
print('original' if 'return aead_ct_memcmp(a, b, len);' in s else 'MUTANT')


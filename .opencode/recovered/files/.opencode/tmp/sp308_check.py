#!/usr/bin/env python3
import io
s = io.open('/mnt/f/AEAD/src/core/aead_internal.h', encoding='utf-8', newline='').read()
print('original' if '(uint32_t)((v - 1u) >> 31) & 1u;' in s else 'MUTANT')


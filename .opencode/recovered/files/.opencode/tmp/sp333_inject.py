#!/usr/bin/env python3
import io
p = '/mnt/f/AEAD/src/soft/digest_api.c'
s = io.open(p, encoding='utf-8', newline='').read()
n = s.count('aead_digest_init')
print('occurrences before: %d' % n)
s2 = s.replace('aead_status aead_digest_init(', 'aead_status sp333_undeclared(', 1)
print('replaced: %s' % (s2 != s))
io.open(p, 'w', encoding='utf-8', newline='').write(s2)


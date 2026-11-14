#!/usr/bin/env python3
# SP279: why does MEMBERISH not match AEAD_B?
import re
MEMBERISH = re.compile(r'\bAEAD_[A-Z0-9_]{2,}\b')
for s in ['AEAD_B', 'AEAD_B member', 'the AEAD_B member', 'AEAD_BC', 'AEAD_B_']:
    print(repr(s), '->', bool(MEMBERISH.search(s)))
# The {2,} requires at least 2 chars after AEAD_
print('AEAD_B has only 1 char after AEAD_:', len('B'))


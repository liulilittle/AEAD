#!/usr/bin/env python3
# SP279: why does MEMBERISH not match AEAD_B in the comment?
import re
MEMBERISH = re.compile(r'\bAEAD_[A-Z0-9_]{2,}\b')
s = 'Documents the AEAD_B member.'
print('MEMBERISH on comment:', MEMBERISH.search(s))
# The gate strips /* and */ first
inner = '/* Documents the AEAD_B member. */'.replace('/*', ' ').replace('*/', ' ')
print('inner:', repr(inner))
print('MEMBERISH on inner:', MEMBERISH.search(inner))


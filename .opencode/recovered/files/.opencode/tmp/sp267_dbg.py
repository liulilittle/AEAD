#!/usr/bin/env python3
import io, os, re

ROOT = '/mnt/f/AEAD'
t = io.open(os.path.join(ROOT, 'include/aead/aead.h'), encoding='utf-8',
           errors='replace').read()
i = t.find('typedef struct aead_alg_info')
body = t[i:t.find('} aead_alg_info;')]

FIELD = re.compile(
    r'^\s*(?:[A-Za-z_][A-Za-z0-9_ \t\*]*?\s+)?([A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*(?:/\*\s*(.*?)\s*\*/)?\s*;',
    re.M)

print('body:')
print(body)
print()
print('matches:')
for m in FIELD.finditer(body):
    print('  name=%r comment=%r' % (m.group(1), m.group(2)))


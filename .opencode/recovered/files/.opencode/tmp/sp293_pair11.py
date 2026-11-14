#!/usr/bin/env python3
# SP293: is the quickstart block 4 difference a CODE difference or a COMMENT
# difference?  The gate strips /* */ and // but NOT #.  The lines are
# CMake comments (# ...).  So the gate treats them as code -> real difference.
# Verify by stripping # comments too.
import io, re
en = io.open('/mnt/f/AEAD/docs/guide/quickstart.en.md', encoding='utf-8', errors='replace').read()
zh = io.open('/mnt/f/AEAD/docs/guide/quickstart.zh.md', encoding='utf-8', errors='replace').read()
def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]
def strip_hash(b):
    return re.sub(r'#[^\n]*', '', b)
be = blocks(en)[4]
bz = blocks(zh)[4]
print('en stripped:', repr(strip_hash(be)))
print('zh stripped:', repr(strip_hash(bz)))
print('equal after # strip:', strip_hash(be).split() == strip_hash(bz).split())


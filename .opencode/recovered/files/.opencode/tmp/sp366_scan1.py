#!/usr/bin/env python3
# SP366: audit aead_backend_selftest switch coverage + arch guards.
import io, os, re
ROOT = '/mnt/f/AEAD'
core = io.open(os.path.join(ROOT, 'src/core/aead_core.c'), encoding='utf-8', errors='replace').read()
hdr = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()

eb = re.search(r'typedef enum aead_backend\s*\{(.*?)\}\s*aead_backend;', hdr, re.S)
enum = re.findall(r'(AEAD_BACKEND_\w+)\s*=\s*(-?\d+)', eb.group(1))
real = [n for n, v in enum if not n.endswith('_COUNT')]
print('enum backends (%d): %s' % (len(real), real))

st = re.search(r'aead_backend_selftest\(aead_backend backend\)\s*\{(.*?)\n\}', core, re.S)
body = st.group(1)
cases = re.findall(r'case\s+(AEAD_BACKEND_\w+)\s*:', body)
print('switch cases (%d): %s' % (len(cases), cases))
print('has default: %s' % ('default:' in body))

# arch guards
guards = re.findall(r'#if\s+defined\((AEAD_ARCH_\w+)\)', body)
print('arch guards: %s' % guards)

# coverage per arch: which backends are handled under which guard
print()
print('=== per-arch handling ===')
# split body by #if blocks
blocks = re.split(r'(#if\s+defined\(AEAD_ARCH_\w+\))', body)
cur = 'NO_GUARD'
for i, b in enumerate(blocks):
    if b.startswith('#if'):
        cur = re.search(r'AEAD_ARCH_\w+', b).group(0)
    else:
        cs = re.findall(r'case\s+(AEAD_BACKEND_\w+)\s*:', b)
        if cs:
            print('  %-20s -> %s' % (cur, cs))

# check: every non-AUTO backend either has a case or falls to default
missing = [n for n in real if n not in cases and n != 'AEAD_BACKEND_AUTO']
print()
print('backends without explicit case (fall to default): %s' % missing)


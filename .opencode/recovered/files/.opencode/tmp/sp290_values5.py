#!/usr/bin/env python3
# SP290: AEAD_VERSION_NUMBER's value spans two lines:
#   #define AEAD_VERSION_NUMBER \
#       AEAD_VERSION_MAKE(AEAD_VERSION_MAJOR, AEAD_VERSION_MINOR, AEAD_VERSION_PATCH)
# header_defines() captures only '\' -> the stored value is wrong.
# If a doc inlines the macro, the comparison is against '\' -> false FAIL.
#
# This is a REAL latent defect: the gate's header value for
# AEAD_VERSION_NUMBER is '\', not the macro expression.
#
# Fix: header_defines() must join backslash-continued lines before capturing
# the value.  Same for the doc block value.
import io, os, re
ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')
# Count how many header macros have a continuation
cont = []
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]+)', txt):
        if m.group(2).rstrip().endswith('\\'):
            cont.append((f, m.group(1)))
print('=== header macros with continuation: %d ===' % len(cont))
for f, n in cont:
    print('  %-22s %s' % (f, n))


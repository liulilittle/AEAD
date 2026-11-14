#!/usr/bin/env python3
# SP267: struct field comments -- do they describe the field they sit on?
# Heuristic: a field whose comment mentions a DIFFERENT field name.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

# Split a struct body into fields, keeping each field's trailing comment.
FIELD = re.compile(r'([A-Za-z_][A-Za-z0-9_ \t\*]*?)\s+([A-Za-z_][A-Za-z0-9_]*)\s*(\[[^\]]*\])?\s*(?:/\*\s*(.*?)\s*\*/)?\s*;', re.S)

suspect = []
total = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(t):
        body = m.group(2)
        for fm in FIELD.finditer(body):
            typ, name, arr, comment = fm.group(1), fm.group(2), fm.group(3), fm.group(4)
            if not comment:
                continue
            total += 1
            # The comment should not name a DIFFERENT field of the same struct.
            other_fields = set()
            for om in FIELD.finditer(body):
                if om.group(2) != name:
                    other_fields.add(om.group(2))
            words = set(re.findall(r'`([a-z_][a-z0-9_]*)`', comment))
            wrong = words & other_fields
            if wrong:
                suspect.append((fn, m.group(3), name, comment, sorted(wrong)))

print('=== fields with comments: %d ===' % total)
print('=== comments naming a different field: %d ===' % len(suspect))
for fn, st, name, comment, wrong in suspect:
    print('  %-22s %-24s field=%-14s comment names %s' % (fn, st, name, wrong))
    print('      comment: %s' % comment[:70])


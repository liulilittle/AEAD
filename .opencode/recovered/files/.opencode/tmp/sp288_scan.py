#!/usr/bin/env python3
# SP288: two candidate blind spots in check-doc-field-comments.py:
#  (1) STRUCT's [^}]* truncates the body if a comment contains '}';
#  (2) FIELD's ^...$ misses multiple fields on one line ("int a, b;").
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

FIELD = re.compile(
    r'^[ \t]*(?:AEAD_ALIGN\([^)]*\)\s*)?'
    r'(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

# (1) STRUCT body truncation
truncated = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(text):
        start = m.end() - len(m.group(0)) + m.group(0).rfind('{')
        depth = 0
        i = start
        while i < len(text):
            if text[i] == '{':
                depth += 1
            elif text[i] == '}':
                depth -= 1
                if depth == 0:
                    break
            i += 1
        real_body = text[start + 1:i]
        if m.group(2) != real_body:
            truncated.append((fn, m.group(3), len(m.group(2)), len(real_body)))

print('=== STRUCT bodies truncated by [^}]*: %d ===' % len(truncated))
for fn, st, a, b in truncated[:10]:
    print('  %-22s %-28s naive=%d real=%d' % (fn, st, a, b))

# (2) FIELD multi-field lines
multi = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(text):
        body = m.group(2)
        matched_lines = set()
        for mm in FIELD.finditer(body):
            matched_lines.add(body.count('\n', 0, mm.start()))
        for ln, line in enumerate(body.splitlines()):
            s = line.strip()
            if not s or s.startswith('/*') or s.startswith('*'):
                continue
            if ln in matched_lines:
                continue
            # a field-looking line not matched
            if re.match(r'^(?:AEAD_ALIGN\([^)]*\)\s*)?(?:const\s+)?[A-Za-z_]', s):
                multi.append((fn, m.group(3), ln, s[:70]))

print()
print('=== field lines NOT matched by FIELD: %d ===' % len(multi))
for fn, st, ln, s in multi[:20]:
    print('  %-22s %-28s %-4d %s' % (fn, st, ln, s))


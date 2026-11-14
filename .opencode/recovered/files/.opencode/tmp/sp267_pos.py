#!/usr/bin/env python3
# Positive control: does the probe detect a deliberately mislabelled comment?
import io, os, re

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

FIELD = re.compile(
    r'^[ \t]*(?:(?P<type>[A-Za-z_][A-Za-z0-9_]*)\s+)?(?P<ptr>\*?\s*)?(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

# A deliberately mislabelled fixture: the `iv_len` comment talks about tag_len.
fixture = '''typedef struct aead_demo {
    size_t      iv_len;         /* preferred tag length; 0 if not an AEAD   */
    size_t      tag_len;
} aead_demo;
'''

for m in STRUCT.finditer(fixture):
    body = m.group(2)
    names = set(mm.group('name') for mm in FIELD.finditer(body))
    for mm in FIELD.finditer(body):
        name, comment = mm.group('name'), mm.group('comment')
        if not comment:
            continue
        words = set(re.findall(r'`([a-z_][a-z0-9_]*)`', comment))
        words |= set(re.findall(r'\b([a-z_][a-z0-9_]{2,})\b', comment.lower()))
        wrong = words & (names - {name})
        print('field=%-10s comment=%r wrong=%s' % (name, comment, sorted(wrong)))


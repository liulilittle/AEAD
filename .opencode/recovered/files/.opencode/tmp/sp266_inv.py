#!/usr/bin/env python3
# SP266: header macro comments -- do they describe what the macro is?
# Heuristic: a macro whose comment mentions a DIFFERENT concept than its name.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

# Capture the comment immediately preceding a #define.
DEF_COMMENT = re.compile(
    r'(?:/\*\s*(.*?)\s*\*/\s*)?#\s*define\s+([A-Z][A-Z0-9_]*)\s*([^\n]*)',
    re.S)

rows = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in DEF_COMMENT.finditer(t):
        comment = (m.group(1) or '').strip()
        name = m.group(2)
        val = m.group(3).strip()
        if name.endswith('_H') or name.endswith('_H_INCLUDED'):
            continue
        rows.append((fn, name, val, comment))

print('=== macros with preceding comments: %d of %d ===' % (
    sum(1 for r in rows if r[3]), len(rows)))

# Flag: a function-like macro (name contains '(' in the define) whose comment
# describes a *size* concept (BYTES/SIZE/LEN), or vice versa.
suspect = []
for fn, name, val, comment in rows:
    if not comment:
        continue
    is_fn = name.startswith('AEAD_') and '(' in val.split('\n')[0][:0] or False
    # Function-like: the define line has the name immediately followed by '('.
    if re.match(r'^%s\(' % re.escape(name), val):
        is_fn = True
    else:
        is_fn = False
    c = comment.lower()
    mentions_size = any(k in c for k in ('bytes', 'size', 'length', 'len'))
    mentions_round = any(k in c for k in ('round', 'align', 'pad', 'up to'))
    if is_fn and mentions_size and not mentions_round:
        suspect.append((fn, name, val, comment))

print('=== function-like macros with size-flavoured comments: %d ===' % len(suspect))
for fn, name, val, comment in suspect:
    print('  %-24s %-28s %s' % (fn, name, comment[:60]))


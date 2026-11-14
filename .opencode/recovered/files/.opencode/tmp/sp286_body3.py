#!/usr/bin/env python3
# SP286: the "inside a body" check fails because the body extent of zip16 is
# 60..73, but the walk-back from zip32 (75) hits index 74 (''), which is NOT
# inside 60..73 -- it is the blank line AFTER the body.  So the walk stops at
# the blank line.  The fix: the walk-back must skip the body AND the blank
# line(s) between the body and the next inline start.
#
# Simplest correct rule: walk back; skip a line if it is:
#   - an inline start line,
#   - inside an inline body (a < j <= b),
#   - a conditional directive,
#   - BLANK (a blank line between two family members is not a section
#     boundary).
import io, os, re

ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')
INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*?\)\s*\{',
    re.M)

p = os.path.join(ROOT, 'src/arm/aead_arm_byteslice.h')
text = io.open(p, encoding='utf-8', errors='replace').read()
lines = text.splitlines()
start_line = {}
for m in INLINE.finditer(text):
    ln = text.count('\n', 0, m.start())
    start_line[ln] = m.group(1)

def body_extent(idx):
    i = idx
    while i < len(lines) and '{' not in lines[i]:
        i += 1
    depth = 0
    while i < len(lines):
        depth += lines[i].count('{') - lines[i].count('}')
        if depth <= 0:
            return i
        i += 1
    return len(lines) - 1

extents = {k: body_extent(k) for k in start_line}

for idx in sorted(start_line):
    j = idx - 1
    while j >= 0:
        s = lines[j].strip()
        if j in start_line:
            j -= 1
            continue
        inside = any(a < j <= b for a, b in extents.items() if a != idx)
        if inside:
            j -= 1
            continue
        if s == '':
            j -= 1
            continue
        m = re.match(r'#\s*(if|ifdef|ifndef|else|elif|endif)\b', s)
        if m:
            j -= 1
            continue
        break
    print('%-28s line %-5d stop=%-5d %r' % (
        start_line[idx], idx + 1, j + 1, lines[j].strip()[:50]))


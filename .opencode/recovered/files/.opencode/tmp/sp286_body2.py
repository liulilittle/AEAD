#!/usr/bin/env python3
# SP286: the walk-back from zip32 (index 75) stops at index 74 ('').
# The body of zip16 spans indices 60..74.  The walk must skip the whole body.
#
# Correct rule: a line is "inside a body" if the number of '{' minus '}'
# between the start of the file and that line is > 0 AND the most recent
# inline start is before it.  Simpler and robust: walk back, and when the
# line closes a brace, jump to the matching '{' line.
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

# For each inline start, find its body extent (matching brace).
# Then the walk-back from idx should skip any line inside another inline's body.
def body_extent(idx):
    # find the '{' on the signature (idx or later), then match braces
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
print('extents:', extents)

# Now walk back from zip32 (75): should skip zip16's body (60..74) and reach
# the comment at 42-43.
for idx in sorted(start_line):
    j = idx - 1
    while j >= 0:
        if j in start_line:
            j -= 1
            continue
        # skip if j is inside another inline's body
        inside = any(a < j <= b for a, b in extents.items() if a != idx)
        if inside:
            j -= 1
            continue
        s = lines[j].strip()
        m = re.match(r'#\s*(if|ifdef|ifndef|else|elif|endif)\b', s)
        if m:
            j -= 1
            continue
        break
    print('%-28s line %-5d stop=%-5d %r' % (
        start_line[idx], idx + 1, j + 1, lines[j].strip()[:50]))


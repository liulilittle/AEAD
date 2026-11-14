#!/usr/bin/env python3
# SP266: macros whose section comment does not match their name.
# A section comment is a /* ... */ line that precedes a group of #defines.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

# Section headers: "/* ---- */" followed by "/* Text */" followed by "/* ---- */".
SECTION = re.compile(
    r'/\*[-=]*\s*\*/\s*\n\s*/\*\s*([^\n*]+?)\s*\*/\s*\n\s*/\*[-=]*\s*\*/\s*\n'
    r'((?:[ \t]*#[^\n]*\n)*)',
    re.M)

# Word stems that a section may talk about.
def stems(text):
    return set(re.findall(r'[A-Za-z][a-z]{2,}', text.lower()))

for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in SECTION.finditer(t):
        title = m.group(1)
        body = m.group(2)
        names = re.findall(r'#\s*define\s+([A-Z][A-Z0-9_]*)', body)
        if not names:
            continue
        ts = stems(title)
        # A macro "fits" the section if its name shares a stem with the title.
        for n in names:
            parts = re.findall(r'[A-Z][a-z]+|[A-Z]+', n.lower())
            if not parts:
                continue
            if not any(p in ts for p in parts):
                print('%-22s %-26s section="%s"' % (fn, n, title))


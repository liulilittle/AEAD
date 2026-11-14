#!/usr/bin/env python3
# SP259: find every `#define` that a docs/api page INLINES in a code block and
# compare it against the real header.  SP248 found drift 2 this way (the en page
# inlined 4 milestones while the header had 7) but only by hand.
import os, re, io

ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
INC = os.path.join(ROOT, 'include/aead')


def header_defines():
    """Map macro name -> (value, header file) for every public #define."""
    out = {}
    for f in sorted(os.listdir(INC)):
        if not f.endswith('.h'):
            continue
        txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
        txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
        for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]+)', txt):
            name, val = m.group(1), m.group(2).strip()
            out.setdefault(name, []).append((val, f))
    return out


def doc_blocks(path):
    txt = io.open(path, encoding='utf-8', errors='replace').read()
    blocks = []
    lines = txt.split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
        if m:
            fence, info = m.group(1), m.group(2)
            body = []
            i += 1
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
                i += 1
            blocks.append((info, '\n'.join(body)))
        i += 1
    return blocks


hdr = header_defines()
print('header macros: %d' % len(hdr))

drift = 0
for f in sorted(os.listdir(D)):
    if not f.endswith('.en.md'):
        continue
    for k, (info, body) in enumerate(doc_blocks(os.path.join(D, f))):
        if info.lower() not in ('c', 'cpp', 'h', ''):
            continue
        # every #define the doc inlines
        for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]+)', body):
            name, val = m.group(1), m.group(2).strip()
            if name not in hdr:
                continue
            # compare the VALUE, ignoring trailing comments
            doc_val = re.sub(r'/\*.*?\*/', '', val).strip()
            doc_val = re.sub(r'//.*$', '', doc_val).strip()
            hdr_vals = [re.sub(r'/\*.*?\*/', '', v).strip() for v, _ in hdr[name]]
            if doc_val not in hdr_vals:
                drift += 1
                print('DRIFT %s block %d: %s' % (f, k, name))
                print('    doc:  %s' % doc_val[:70])
                print('    hdr:  %s' % hdr_vals[0][:70])

print()
print('total value drift: %d' % drift)


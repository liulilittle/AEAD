#!/usr/bin/env python3
# SP259: verify that every #define a docs/api page INLINES carries the same
# VALUE as the real header.
#
# SP248 found drift 2 by hand (the en page inlined 4 milestones while the
# header had 7); this gate automates the value comparison so a changed header
# value cannot silently desync the docs.
#
# Scope: only macros the doc actually inlines.  A doc that mentions a constant
# in prose without inlining it is not checked here (that is a much noisier
# problem -- see the separate macro-usage report).
import io, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
D = os.path.join(ROOT, 'docs/api')
INC = os.path.join(ROOT, 'include/aead')


def header_defines():
    """macro name -> list of (value, header file)."""
    out = {}
    if not os.path.isdir(INC):
        print('RESULT: FAIL -- header directory %s is missing; the scan is not working' % INC)
        sys.exit(1)
    for f in sorted(os.listdir(INC)):
        if not f.endswith('.h'):
            continue
        txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
        txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
        for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]+)', txt):
            out.setdefault(m.group(1), []).append((m.group(2).strip(), f))
    return out


def clean(v):
    v = re.sub(r'/\*.*?\*/', '', v)
    v = re.sub(r'//.*$', '', v)
    return ' '.join(v.split())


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


def main():
    hdr = header_defines()
    failures = 0
    checked = 0

    if not os.path.isdir(D):
        print('RESULT: FAIL -- docs directory %s is missing; the scan is not working' % D)
        return 1
    for f in sorted(os.listdir(D)):
        if not f.endswith('.md'):
            continue
        for k, (info, body) in enumerate(doc_blocks(os.path.join(D, f))):
            if info.lower() not in ('c', 'cpp', 'h', ''):
                continue
            for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]+)', body):
                name, val = m.group(1), clean(m.group(2))
                if name not in hdr:
                    continue
                checked += 1
                hdr_vals = [clean(v) for v, _ in hdr[name]]
                if val not in hdr_vals:
                    failures += 1
                    print('FAIL %s block %d: %s' % (f, k, name))
                    print('    doc: %s' % val[:70])
                    print('    hdr: %s' % hdr_vals[0][:70])

    if failures:
        print('RESULT: FAIL -- %d of %d inlined macro(s) disagree with the header'
              % (failures, checked))
        return 1
    if checked == 0:
        print('RESULT: FAIL -- zero inlined macros found in the docs; the scan is not working')
        return 1
    print('RESULT: PASS -- all %d inlined macro(s) match the header' % checked)
    return 0


if __name__ == '__main__':
    sys.exit(main())

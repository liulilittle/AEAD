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

ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
INC = os.path.join(ROOT, 'include/aead')


def join_continuations(txt):
    r"""Join backslash-continued lines so a multi-line macro value is whole.
    out = {}
    A `#define X \` followed by an indented expression is one macro whose
    value spans lines; capturing only the first line would store '\' as the
    value and any doc inlining the real expression would be reported as a
        txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
        txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
        for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]+)', txt):
            out.setdefault(m.group(1), []).append((m.group(2).strip(), f))
    return out
def header_defines():
    """macro name -> list of (value, header file)."""
def clean(v):
    for f in sorted(os.listdir(INC)):
        if not f.endswith('.h'):
    return ' '.join(v.split())
        txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
        txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
        txt = join_continuations(txt)
        for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]+)', txt):
            out.setdefault(m.group(1), []).append((m.group(2).strip(), f))
    lines = txt.split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
    v = re.sub(r'/\*.*?\*/', '', v)
            fence, info = m.group(1), m.group(2)
    return ' '.join(v.split())
            i += 1
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
    txt = io.open(path, encoding='utf-8', errors='replace').read()
            blocks.append((info, '\n'.join(body)))
    lines = txt.split('\n')
    return blocks
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
        if m:
            fence, info = m.group(1), m.group(2)
            body = []
            i += 1
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
        if not f.endswith('.md'):
            blocks.append((info, '\n'.join(body)))
        for k, (info, body) in enumerate(doc_blocks(os.path.join(D, f))):
            if info.lower() not in ('c', 'cpp', 'h', ''):
                continue
            for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]+)', body):
                name, val = m.group(1), clean(m.group(2))
                if name not in hdr:
                    # The doc inlines a macro the header does not define: a
                    # ghost.  Silently skipping it would let a stale doc name
                    # survive forever, so FAIL and name the macro.
                if val not in hdr_vals:
                    print('FAIL %s block %d: %s' % (f, k, name))
                    print('FAIL %s block %d: %s' % (f, k, name))
        for k, (info, body) in enumerate(doc_blocks(os.path.join(D, f))):
                    print('    hdr: <not defined in any public header>')
                checked += 1
            for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]+)',
        print('RESULT: FAIL -- %d of %d inlined macro(s) disagree with the header'
                name, val = m.group(1), clean(m.group(2))
                    print('FAIL %s block %d: %s' % (f, k, name))
    print('RESULT: PASS -- all %d inlined macro(s) match the header' % checked)
                    # ghost.  Silently skipping it would let a stale doc name
                    # survive forever, so FAIL and name the macro.
                    checked += 1
                    failures += 1
        print('RESULT: FAIL -- %d of %d inlined macro(s) disagree with the header'
                    print('    doc: %s' % val[:70])
        return 1
    print('RESULT: PASS -- all %d inlined macro(s) match the header' % checked)
    return 0


if __name__ == '__main__':
    sys.exit(main())

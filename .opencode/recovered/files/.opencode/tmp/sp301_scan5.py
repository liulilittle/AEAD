#!/usr/bin/env python3
# SP301: the import ran the gate's main code (it executes at import).
# The output shows 0 mismatches.  But my "BOTH" loop didn't run because the
# gate's module-level code ran first and called sys.exit?  No -- it printed
# the gate's own output then continued.  Actually the gate has no __main__
# guard, so importing it RUNS the whole gate (printing its report).  My scan
# code after the import never ran because sys.exit(0) was called.
# Re-run the scan by exec'ing only the regexes.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')
DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)
DECL_STAR = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ ]*\*) *([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

def code_blocks(t):
    lines = t.split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
        if m:
            fence = m.group(1)
            body = []
            i += 1
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
                i += 1
            yield '\n'.join(body)
        i += 1

both = 0
for fn in sorted(os.listdir(DOCS)):
    if not fn.endswith('.md'):
        continue
    t = io.open(os.path.join(DOCS, fn), encoding='utf-8', errors='replace').read()
    for block in code_blocks(t):
        block = strip_comments(block)
        for m1 in DECL.finditer(block):
            for m2 in DECL_STAR.finditer(block):
                if m1.group(2) == m2.group(2) and m1.start() == m2.start():
                    both += 1
                    if both <= 5:
                        print('BOTH: %s :: %s' % (fn, m1.group(2)))
print('=== declarations matching BOTH regexes: %d ===' % both)


#!/usr/bin/env python3
# SP296: the gate's output is mixed with the probe.  Run the probe's core
# without importing the gate's main (which prints).
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ \t\*]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)
DECL_STAR = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ ]*\*) *([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
both = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read())
    names_decl = set(m.group(2) for m in DECL.finditer(text))
    names_star = set(m.group(2) for m in DECL_STAR.finditer(text))
    overlap = names_decl & names_star
    if overlap:
        both.append((fn, sorted(overlap)))
print('=== declarations matched by BOTH: %d ===' % len(both))
for fn, names in both[:10]:
    print('  %-22s %s' % (fn, names))


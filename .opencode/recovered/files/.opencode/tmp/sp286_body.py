#!/usr/bin/env python3
# SP286: the walk-back must skip function BODIES between inline definitions.
# A body is the region from a '{' at the end of a signature to its matching
# '}'.  The simplest correct rule: when walking back, if the line is part of
# an inline function's body (i.e. it is between a start_line and its closing
# brace), skip it.
#
# Simpler: the walk-back should stop only at a line that is NOT:
#   - an inline start line,
#   - a conditional-compilation directive,
#   - inside a function body.
# A line is inside a body if a '{' opened after the last '*/' and before it.
import io, os, re

ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')
INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*?\)\s*\{',
    re.M)

# Test the current gate logic on aead_arm_byteslice.h to see why zip32 is
# not covered by the zip16 comment.
p = os.path.join(ROOT, 'src/arm/aead_arm_byteslice.h')
text = io.open(p, encoding='utf-8', errors='replace').read()
lines = text.splitlines()
start_line = {}
for m in INLINE.finditer(text):
    ln = text.count('\n', 0, m.start())
    start_line[ln] = m.group(1)
print('start_line:', start_line)
# zip16 starts at index 57 (line 58), zip32 at 75 (line 76).
# The comment above zip16 is at line 43-44 (index 42-43).
# Walk back from zip32 (index 75): 74='}', 73='#endif', 72='}', 71='*hi=...',
# ... these are zip16's BODY.  The walk stops at 74 ('}').
print('line 75 (index 74):', repr(lines[74]))


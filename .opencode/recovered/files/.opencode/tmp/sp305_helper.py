#!/usr/bin/env python3
# SP305: selftest helpers (avoid backticks in heredoc).
import sys, os, importlib.util
ROOT = sys.argv[1]
sys.path.insert(0, os.path.join(ROOT, 'scripts'))
from docgate_common import blocks

FENCE3 = chr(96) * 3
FENCE3T = '~' * 3

# 1. ``` and ~~~ both work.
assert len(list(blocks(FENCE3 + 'c\nint x;\n' + FENCE3 + '\n'))) == 1, '``` fence failed'
assert len(list(blocks(FENCE3T + '\nint y;\n' + FENCE3T + '\n'))) == 1, '~~~ fence failed'
assert len(list(blocks(FENCE3 + '\nint z;\n' + FENCE3T + '\n'))) == 1, 'mismatched fence should run to EOF'
assert len(list(blocks('no fences\n'))) == 0, 'no fence should yield nothing'
print('  ok: blocks supports ``` and ~~~')

# 2. check-doc-signatures.py uses the shared blocks.
spec = importlib.util.spec_from_file_location('sig', os.path.join(ROOT, 'scripts', 'check-doc-signatures.py'))
m = importlib.util.module_from_spec(spec)
try:
    spec.loader.exec_module(m)
except SystemExit:
    pass
same = getattr(m, 'code_blocks', None) is blocks
print('  check-doc-signatures.py uses shared blocks: %s' % same)
assert same
print('  ok')


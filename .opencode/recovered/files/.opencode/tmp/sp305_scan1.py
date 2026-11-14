#!/usr/bin/env python3
import sys
sys.path.insert(0, '/mnt/f/AEAD/scripts')
from docgate_common import blocks
md1 = '~~~\nint x;\n~~~\n'
md2 = '```c\nint y;\n```\n'
md3 = '```\nint z;\n~~~\n'  # mismatched fences -> no block
print('~~~ blocks: %d' % len(list(blocks(md1))))
print('``` blocks: %d' % len(list(blocks(md2))))
print('mismatched fences: %d' % len(list(blocks(md3))))


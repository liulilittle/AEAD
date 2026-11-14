#!/usr/bin/env python3
# SP295: all continuation lines start with '*' -> the gate's guard skips them.
# So split_members() is safe for the current tree.  But it is a latent defect:
# a continuation line NOT starting with '*' would be processed.
# Verify the guard: does the gate skip a line like '  bar, baz' inside a
# multi-line comment?  Simulate.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-enum-comments.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
# a fake enum with a continuation line not starting with '*'
body = '''typedef enum x {
    /* foo
       BAR, BAZ */
    AEAD_X_A,
    AEAD_X_B
} x;'''
# find the enum
for m in g.ENUM.finditer(body):
    b = m.group(2)
    for i, line in enumerate(b.splitlines()):
        s = line.strip()
        if not s or s.startswith('/*') or s.startswith('*'):
            print('  skip line %d: %r' % (i, s[:40]))
            continue
        parts = g.split_members(line)
        print('  process line %d: %r -> parts=%r' % (i, s[:40], [p.strip()[:20] for p in parts]))
        for p in parts:
            mm = g.MEMBER.match(p)
            if mm:
                print('    MEMBER: %s' % mm.group('name'))


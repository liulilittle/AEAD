#!/usr/bin/env python3
# SP293: check-doc-pair-consistency.py's blocks() only matches ```lang\n...
# (2) A block with content on the fence line is missed.
# (3) A block whose closing fence has trailing text is missed.
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
issues = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        # opening fence with content
        for m in re.finditer(r'```([a-zA-Z]*)([^\n]*)\n', t):
            if m.group(2).strip():
                issues.append(('open-content', os.path.relpath(os.path.join(dirpath, fn), ROOT),
                               m.group(0)[:40]))
        # closing fence with trailing text
        lines = t.splitlines()
        in_block = False
        fence = None
        for i, line in enumerate(lines):
            if not in_block:
                m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', line)
                if m:
                    in_block = True
                    fence = m.group(1)
            else:
                if re.match(r'^\s*' + re.escape(fence) + r'\s*$', line):
                    in_block = False
                elif re.match(r'^\s*' + re.escape(fence) + r'\s*\S', line):
                    issues.append(('close-text', os.path.relpath(os.path.join(dirpath, fn), ROOT),
                                   line.strip()[:40]))
print('=== fence issues: %d ===' % len(issues))
for kind, rel, s in issues[:10]:
    print('  %-12s %-40s %s' % (kind, rel, s))


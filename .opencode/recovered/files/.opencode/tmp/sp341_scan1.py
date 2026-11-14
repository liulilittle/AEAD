#!/usr/bin/env python3
# SP341: scan for `if cmd; then ... fi` followed by rc=$? (same family as D-667).
import io, os, glob, re
ROOT = '/mnt/f/AEAD'
hits = []
for p in glob.glob(os.path.join(ROOT, 'scripts', '**', '*.sh'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    lines = s.splitlines()
    for i, l in enumerate(lines):
        if re.match(r'^\s*if\s+"?\$', l):
            # look ahead for rc=$? within 8 lines, before any other command
            for j in range(i + 1, min(i + 10, len(lines))):
                if re.match(r'^\s*(local\s+)?rc=\$\?', lines[j]):
                    hits.append((os.path.relpath(p, ROOT), i + 1, j + 1, l.strip()))
                    break
                # stop if a command other than fi/else/elif appears
                if re.match(r'^\s*(fi|else|elif)\b', lines[j]):
                    continue
                if re.match(r'^\s*\S', lines[j]) and not re.match(r'^\s*(fi|else|elif|#)', lines[j]):
                    break
print('hits: %d' % len(hits))
for h in hits:
    print('  %s: if@%d rc@%d  %s' % h)


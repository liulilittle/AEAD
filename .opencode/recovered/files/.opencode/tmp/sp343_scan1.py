#!/usr/bin/env python3
# SP343: scan for $(cmd | tee ...) followed by $? capture (subshell PIPESTATUS).
# In `OUT=$(run | tee "$LOG")`, the $? after the assignment is the assignment's
# status (0 if the substitution succeeded), NOT the pipeline's. PIPESTATUS[0]
# inside the substitution refers to the subshell, not the caller.
import io, os, glob, re
ROOT = '/mnt/f/AEAD'
hits = []
for p in glob.glob(os.path.join(ROOT, 'scripts', '**', '*.sh'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    lines = s.splitlines()
    for i, l in enumerate(lines):
        # assignment with command substitution containing a pipe
        if re.search(r'^\s*\w+=\$\(.*\|.*\)', l):
            # look ahead for rc=$? / RC=$?
            for j in range(i + 1, min(i + 4, len(lines))):
                t = lines[j].strip()
                if re.search(r'^\w+_?rc=\$\?$|^\w+_?rc=\$\{?PIPESTATUS', t, re.I):
                    hits.append((os.path.relpath(p, ROOT), i + 1, j + 1,
                                 l.strip()[:80], t[:60]))
                    break
                if t and not t.startswith('#'):
                    break
print('hits: %d' % len(hits))
for h in hits:
    print('  %s: subst@%d rc@%d' % h[:3])
    print('    subst: %s' % h[3])
    print('    rc   : %s' % h[4])


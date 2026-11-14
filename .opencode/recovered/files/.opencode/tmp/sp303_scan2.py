#!/usr/bin/env python3
# SP303: compare the DUPLICATE function bodies to see if they are identical
# (true duplication, C4-C6 violation) or differ (intentional per-gate logic).
import io, os, re, hashlib
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')

def func_body(s, name):
    m = re.search(r'^def\s+%s\s*\(.*?\n(?:(?:    .*|)\n)*' % re.escape(name), s, re.M)
    if not m:
        return None
    return m.group(0)

targets = {
    'strip_comments': ['check-doc-args.py', 'check-doc-commands.py',
                       'check-doc-enums.py', 'check-doc-orphans.py',
                       'check-doc-signatures.py', 'check-doc-structs.py',
                       'check-doc-typedefs.py', 'check-doc-values.py'],
    'documented_files': ['check-doc-args.py', 'check-doc-commands.py',
                         'check-doc-values.py'],
    'all_text': ['check-doc-macro-usage.py', 'check-doc-orphans.py'],
    'documented_invocations': ['check-doc-args.py', 'check-doc-values.py'],
}
for name, files in targets.items():
    print('=== %s ===' % name)
    bodies = {}
    for f in files:
        p = os.path.join(SCRIPTS, f)
        if not os.path.isfile(p):
            continue
        s = io.open(p, encoding='utf-8', errors='replace').read()
        b = func_body(s, name)
        if b is None:
            print('  %-34s (not found)' % f)
            continue
        h = hashlib.md5(b.encode()).hexdigest()[:8]
        bodies.setdefault(h, []).append(f)
    for h, fs in bodies.items():
        print('  %-8s %s' % (h, ', '.join(sorted(fs))))
    if len(bodies) > 1:
        print('  *** DIVERGENT (%d variants) ***' % len(bodies))
    print()


#!/usr/bin/env python3
# SP252: find how each value flag's VALUE is validated -- a second case
# statement, a regex, an arithmetic check, or nothing at all.
import os, re, io

ROOT = '/mnt/f/AEAD'
SCRIPTS = ['scripts/build-wsl.sh', 'scripts/check-cxx-overhead.sh',
           'scripts/check-doc-snippets.sh']

for s in SCRIPTS:
    p = os.path.join(ROOT, s)
    txt = io.open(p, encoding='utf-8', errors='replace').read()
    print('=== %s ===' % s)
    # find all case statements and what they switch on
    for m in re.finditer(r'case\s+"\$\{?(\w+)\}?"\s+in(.*?)esac', txt, re.S):
        var = m.group(1)
        body = m.group(2).strip()
        line_no = txt[:m.start()].count('\n') + 1
        print('  case $%s (line %d): %s' % (var, line_no, body.replace('\n', ' | ')[:100]))
    # arithmetic / numeric checks
    for m in re.finditer(r'^\s*(?:if\s+)?\[?[ "\']?\$?\{?(\w+)\}?\s*[-=<>!]', txt, re.M):
        line_no = txt[:m.start()].count('\n') + 1
        print('  numeric test near line %d' % line_no)
    # grep for the flag names and show the following 6 lines
    for flag in ['COMPILER', 'JOBS', 'REPS', 'BUILD_DIR', 'RUN']:
        for m in re.finditer(r'\b%s\b' % flag, txt):
            line_no = txt[:m.start()].count('\n') + 1
            ctx = txt.split('\n')[line_no - 1:line_no + 5]
            print('  --- %s (line %d) ---' % (flag, line_no))
            for c in ctx:
                print('      ' + c[:88])
            break
    print()


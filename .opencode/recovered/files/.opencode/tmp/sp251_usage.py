#!/usr/bin/env python3
# SP251: extract each script's usage line and the exact argument forms the docs
# use, so we can build an automatic assertion that every documented invocation
# is accepted by the script.
import os, re, io

ROOT = '/mnt/f/AEAD'

SCRIPTS = [
    'scripts/build-wsl.sh',
    'scripts/check-cxx-matrix.sh',
    'scripts/check-cxx-overhead.sh',
    'scripts/check-doc-snippets.sh',
]

for s in SCRIPTS:
    p = os.path.join(ROOT, s)
    txt = io.open(p, encoding='utf-8', errors='replace').read()
    print('=== %s ===' % s)
    # usage lines: lines mentioning Usage or starting with the script name
    for i, ln in enumerate(txt.split('\n'), 1):
        if re.search(r'(Usage:|usage\(\))', ln):
            print('  %d: %s' % (i, ln.strip()[:100]))
    # the case statement that dispatches arguments
    m = re.search(r'while \[ \$# -gt 0 \]; do(.*?)\ndone', txt, re.S)
    if m:
        print('  --- argument dispatch ---')
        for ln in m.group(1).split('\n'):
            if re.match(r'\s+\S+\)', ln) or '--' in ln:
                print('    ' + ln.strip()[:90])
    print()


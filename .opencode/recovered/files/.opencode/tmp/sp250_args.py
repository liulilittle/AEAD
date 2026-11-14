#!/usr/bin/env python3
# SP250: for each script the docs invoke, check that the documented argument
# form is accepted by the script (parses its usage/argument handling).
import os, re, io

ROOT = '/mnt/f/AEAD'

calls = {
    'scripts/build-wsl.sh': ['release native', 'release native --compiler clang',
                             'release aarch64'],
    'scripts/check-cxx-matrix.sh': [''],
    'scripts/check-cxx-overhead.sh': [''],
    'scripts/check-doc-snippets.sh': ['--run'],
}

for script, argsets in calls.items():
    p = os.path.join(ROOT, script)
    txt = io.open(p, encoding='utf-8', errors='replace').read()
    print('=== %s ===' % script)
    # find the usage line / case statement
    usage = [ln.strip() for ln in txt.split('\n')
             if re.search(r'usage|Usage|USAGE', ln)]
    for u in usage[:3]:
        print('  usage: ' + u[:100])
    # find accepted first-positional values
    firsts = set()
    for m in re.finditer(r'^\s*(?:release|debug|native|aarch64|arm32|riscv64|wasm)\b', txt, re.M):
        firsts.add(m.group(1))
    print('  literal modes seen: %s' % sorted(firsts))
    # does it accept --compiler / --run?
    for flag in ['--compiler', '--run']:
        print('  accepts %-12s %s' % (flag, flag in txt))
    print()


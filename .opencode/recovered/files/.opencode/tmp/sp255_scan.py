#!/usr/bin/env python3
# SP255: scan every benchmark's argument parsing for the same class of bug:
# strtoul/strtol/atoi used without checking the `end` pointer, the sign, or 0.
import os, re, io

ROOT = '/mnt/f/AEAD'

# All benchmark sources.
benches = []
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'tests')):
    dirnames[:] = [d for d in dirnames if d != 'CMakeFiles']
    for f in filenames:
        if f.startswith('bench_') and f.endswith(('.c', '.cpp')):
            benches.append(os.path.join(dirpath, f))
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'bench')):
    dirnames[:] = [d for d in dirnames if d != 'CMakeFiles']
    for f in filenames:
        if f.startswith('bench_') and f.endswith(('.c', '.cpp')):
            benches.append(os.path.join(dirpath, f))

print('=== %d benchmark sources ===' % len(benches))

# Patterns that parse a number from argv.
PARSE = re.compile(r'\b(strtoul|strtol|strtoull|strtoll|atoi|atol|sscanf)\s*\(')

for b in sorted(set(benches)):
    rel = os.path.relpath(b, ROOT)
    txt = io.open(b, encoding='utf-8', errors='replace').read()
    hits = []
    for m in PARSE.finditer(txt):
        line_no = txt[:m.start()].count('\n') + 1
        line = txt.split('\n')[line_no - 1].strip()
        hits.append((line_no, m.group(1), line[:80]))
    if hits:
        print()
        print('=== %s ===' % rel)
        for line_no, fn, line in hits:
            print('  %d: [%s] %s' % (line_no, fn, line))
        # does the file check the `end` pointer or the sign?
        has_end_check = bool(re.search(r'end\s*==|end\s*!=|\*end|endptr', txt))
        has_sign_check = bool(re.search(r"==\s*0\s*\)|<=\s*0|<\s*1|>\s*0', txt))
        print('  end-pointer check: %s | zero/sign guard: %s'
              % (has_end_check, has_sign_check))


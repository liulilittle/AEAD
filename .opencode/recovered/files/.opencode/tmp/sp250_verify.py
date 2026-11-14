#!/usr/bin/env python3
# SP250: for every command in README.md and docs/*.md that names a script or a
# cmake/ctest target, verify the script exists and the target is real.
import os, re, io

ROOT = '/mnt/f/AEAD'

targets = [os.path.join(ROOT, 'README.md')]
for f in sorted(os.listdir(os.path.join(ROOT, 'docs'))):
    if f.endswith('.md'):
        targets.append(os.path.join(ROOT, 'docs', f))

script_calls = {}   # script path -> set of docs
cmake_targets = {}  # target -> set of docs
ctest_dirs = {}     # dir -> set of docs

for t in targets:
    rel = os.path.relpath(t, ROOT)
    txt = io.open(t, encoding='utf-8', errors='replace').read()
    # strip comments so commented-out commands are not checked
    txt = re.sub(r'^\s*#.*$', '', txt, flags=re.M)
    for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)', txt):
        script_calls.setdefault(m.group(1), set()).add(rel)
    for m in re.finditer(r'--target\s+([A-Za-z0-9_.-]+(?:\s+[A-Za-z0-9_.-]+)*)', txt):
        for tg in m.group(1).split():
            cmake_targets.setdefault(tg, set()).add(rel)
    for m in re.finditer(r'--test-dir\s+([^\s]+)', txt):
        ctest_dirs.setdefault(m.group(1), set()).add(rel)

print('=== script calls ===')
missing = 0
for s, docs in sorted(script_calls.items()):
    p = os.path.join(ROOT, s)
    ok = os.path.isfile(p)
    if not ok:
        missing += 1
    print('  %-46s %-5s %s' % (s, ok, ', '.join(sorted(docs))))
print('  missing: %d' % missing)

print()
print('=== ctest --test-dir ===')
for d, docs in sorted(ctest_dirs.items()):
    p = os.path.join(ROOT, d)
    print('  %-40s exists=%-5s %s' % (d, os.path.isdir(p), ', '.join(sorted(docs))))

print()
print('=== cmake --target (checked against a configured tree) ===')
# Check targets against the wsl-release-native tree's build.ninja
ninja = os.path.join(ROOT, 'build/wsl-release-native/build.ninja')
known = set()
if os.path.isfile(ninja):
    txt = io.open(ninja, encoding='utf-8', errors='replace').read()
    # build <output>: <rule> ...   -> outputs are targets
    for m in re.finditer(r'^build\s+([^\s:]+):', txt, re.M):
        known.add(os.path.basename(m.group(1)))
    for m in re.finditer(r'^build\s+([^\s:]+):', txt, re.M):
        known.add(m.group(1))
print('  targets known to build.ninja: %d' % len(known))
for tg, docs in sorted(cmake_targets.items()):
    # a target may be a path like tests/digest/bench_digest
    base = os.path.basename(tg)
    hit = tg in known or base in known or any(k.endswith('/' + base) for k in known)
    if not hit:
        print('  %-30s NOT FOUND  (%s)' % (tg, ', '.join(sorted(docs))))
print('  (only NOT FOUND printed)')


#!/usr/bin/env python3
# SP298: 9 invocations in unscanned docs (docs/build/, docs/guide/).
# Are their arguments accepted?  Check each.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-args.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        rel = os.path.relpath(os.path.join(dirpath, fn), ROOT)
        if not (rel.startswith('docs/build/') or rel.startswith('docs/guide/')):
            continue
        t = re.sub(r'^\s*#.*$', '', io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read(), flags=re.M)
        for m in re.finditer(r'(?:\bbash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)((?:[ \t]+[^\s#`]+)*)', t):
            script = m.group(1)
            args = m.group(2).split()
            path = os.path.join(ROOT, script)
            disp = g.dispatcher(path)
            if disp is None:
                print('%s :: %s :: NO DISPATCHER (%d args)' % (rel, script, len(args)))
                continue
            bad = [a for a in args if not g.arg_accepted(a, disp, None)]
            if bad:
                print('%s :: %s :: REJECTED %s' % (rel, script, bad))
print('done')


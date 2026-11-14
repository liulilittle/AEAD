#!/usr/bin/env python3
# SP299: b.sh --jobs is positive_int even with MUTANT C.  Why?  The case body
# is ''|*[!0-9]*) -- the gate's token loop:
#   tok='' -> skipped (tok == '')
#   tok='*[!0-9]*' -> skipped (starts with '*')
# So vals is EMPTY -> the enum branch is not taken -> falls through to the
# numeric guard -> positive_int.  The negation flag is never needed here!
# MUTANT C survives because vals is empty, not because negation is ignored.
# The real-tree build-wsl.sh case body is ''|*[!0-9]*) too -- same.
# So the negation-pattern fix is DEAD CODE: no case body produces a non-empty
# vals set with a negation token.
# Confirm: which scripts have a case body with a literal '' AND other tokens?
import importlib.util, os, re, io
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-values.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
ROOT = '/mnt/f/AEAD'
for f in sorted(os.listdir(os.path.join(ROOT, 'scripts'))):
    if not f.endswith('.sh'):
        continue
    p = os.path.join(ROOT, 'scripts', f)
    txt = io.open(p, encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'case\s+"\$\{(\w+)\}"\s+in(.*?)esac', txt, re.S):
        var, body = m.group(1), m.group(2)
        toks = []
        for line in body.split('\n'):
            mm = re.match(r'^\s*([^)]+)\)', line)
            if mm:
                toks.extend(t.strip() for t in mm.group(1).split('|'))
        if any(t in ("''",) for t in toks):
            print('%s: var=%s toks=%s' % (f, var, toks[:8]))


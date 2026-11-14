#!/usr/bin/env python3
# SP298: 7 group headers, all printed (no truncation).  No defect.
# Next: check-doc-macro-values.py's `header_defines()` uses [^\n]+ which
# captures the trailing comment as part of the value.  clean() strips it.
# But the DOC value capture also uses [^\n]+ -- a doc inlining a macro whose
# value has a trailing comment is cleaned too.  Symmetric.  No defect.
#
# Next: check-doc-args.py's `documented_invocations()` matches
# `bash scripts/x.sh` but NOT `./scripts/x.sh` (the regex is
# (?:bash|\./)\s*(scripts/...)).  Check: does any doc use ./scripts/?
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
forms = set()
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'(\./scripts/[A-Za-z0-9_.-]+\.sh)', t):
            forms.add(m.group(1))
        for m in re.finditer(r'\b(bash)\s+(scripts/[A-Za-z0-9_.-]+\.sh)', t):
            forms.add('bash ' + m.group(2))
print('=== invocation forms: %d ===' % len(forms))
for f in sorted(forms)[:15]:
    print('  ' + f)
# check ./scripts/ specifically
print()
print('=== ./scripts/ forms ===')
for f in sorted(forms):
    if f.startswith('./'):
        print('  ' + f)


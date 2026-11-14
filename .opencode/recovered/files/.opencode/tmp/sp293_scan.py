#!/usr/bin/env python3
# SP293: check-doc-values.py blind spots:
#  (1) value_validations() only detects a validator via a second `case "$VAR"`
#      or a numeric guard.  A script that validates with `[ "$VAR" -gt 0 ]`
#      or `case "$VAR" in ''|*[!0-9]*)` is missed.
#  (2) value_ok() for 'positive_int' uses isdigit() -- a value like "007" is
#      accepted; a negative "-1" is rejected.  Fine.
#  (3) The 'enum' validator collects tokens but a token like 'gcc|clang' is
#      split; a token with a trailing ')' is stripped.  OK.
#  (4) documented_invocations() matches `bash scripts/x.sh` but not
#      `scripts/x.sh` (without bash) or `sh scripts/x.sh`.
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
# (4) invocation forms in docs
forms = set()
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'\b(bash|\./|sh)\s+(scripts/[A-Za-z0-9_.-]+\.sh)', t):
            forms.add(m.group(1))
print('=== invocation prefixes in docs: %s ===' % sorted(forms))
# also README
t = io.open(os.path.join(ROOT, 'README.md'), encoding='utf-8', errors='replace').read()
for m in re.finditer(r'\b(bash|\./|sh)\s+(scripts/[A-Za-z0-9_.-]+\.sh)', t):
    forms.add(m.group(1))
print('with README: %s' % sorted(forms))

# (1) validators in scripts that use other patterns
SCRIPTS = os.path.join(ROOT, 'scripts')
other = []
for fn in sorted(os.listdir(SCRIPTS)):
    if not fn.endswith('.sh'):
        continue
    txt = io.open(os.path.join(SCRIPTS, fn), encoding='utf-8', errors='replace').read()
    # a numeric guard not matching the gate's patterns
    if re.search(r'\[\s*"\$[A-Z_]+"\s+-gt\s+0\s*\]', txt):
        other.append((fn, '-gt 0'))
print()
print('=== scripts with -gt 0 guard: %d ===' % len(other))
for fn, p in other[:10]:
    print('  %-30s %s' % (fn, p))


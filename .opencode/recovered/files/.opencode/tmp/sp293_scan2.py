#!/usr/bin/env python3
# SP293: check-doc-values.py's value_validations() only looks for a second
# `case "$VAR"` or a numeric guard.  Check whether any script validates a
# value with a pattern the gate misses -- e.g. `case "$VAR" in ''|*[!0-9]*)`
# or `[ "$VAR" -eq 0 ]`.
import io, os, re
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')
# Find all value-validating patterns in all scripts
patterns = {}
for fn in sorted(os.listdir(SCRIPTS)):
    if not fn.endswith('.sh'):
        continue
    txt = io.open(os.path.join(SCRIPTS, fn), encoding='utf-8', errors='replace').read()
    # a case on a variable
    for m in re.finditer(r'case\s+"\$\{?([A-Z_]+)\}?"\s+in(.*?)esac', txt, re.S):
        patterns.setdefault('case $%s' % m.group(1), []).append(fn)
    # a numeric guard
    for m in re.finditer(r'\[\s*"\$\{?([A-Z_]+)\}?[^\]]*(-eq|-ne|-gt|-ge|-lt|-le)[^\]]*\]', txt):
        patterns.setdefault('guard $%s' % m.group(1), []).append(fn)
    # a regex guard
    for m in re.finditer(r'\$\{?([A-Z_]+)\}?[^!\n]*!~\s*\^', txt):
        patterns.setdefault('regex $%s' % m.group(1), []).append(fn)
for p in sorted(patterns):
    print('%-20s %d scripts: %s' % (p, len(patterns[p]), ', '.join(patterns[p][:4])))


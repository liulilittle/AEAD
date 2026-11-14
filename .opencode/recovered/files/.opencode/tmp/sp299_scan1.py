#!/usr/bin/env python3
# SP299: check-doc-values.py shares the SP298 defects.
# (1) documented_files() only top-level docs/*.md -> misses docs/build/ and docs/guide/.
# (2) \b(?:bash|\./) -> \b blocks the ./ branch.
# (3) no quote stripping.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-values.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
print('=== files the gate sees ===')
for f in g.documented_files():
    print('  ' + f)
print()
print('=== documented invocations ===')
for rel, script, args in g.documented_invocations():
    print('  %-44s %-34s %s' % (rel, script, args))


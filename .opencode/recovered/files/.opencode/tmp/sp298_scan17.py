#!/usr/bin/env python3
# SP298: 5 ./scripts/ forms exist.  The gate's regex (?:bash|\./)\s*(scripts/...)
# matches them.  Verify by checking the gate's documented_invocations output.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-args.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
seen = set()
for rel, script, args in g.documented_invocations():
    seen.add(script)
print('=== scripts the gate sees: %d ===' % len(seen))
for s in sorted(seen):
    print('  ' + s)


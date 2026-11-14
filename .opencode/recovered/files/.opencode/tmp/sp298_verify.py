#!/usr/bin/env python3
# SP298: verify the gate now sees the ./scripts/ invocations and strips quotes.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-args.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
seen = {}
for rel, script, args in g.documented_invocations():
    seen.setdefault(script, []).append((rel, args))
print('=== scripts the gate sees: %d ===' % len(seen))
for s in sorted(seen):
    print('  %-40s %d invocations' % (s, len(seen[s])))
# check the previously-missed ones
print()
print('=== ./scripts/ invocations ===')
for rel, script, args in g.documented_invocations():
    if 'VERIFICATION_BUILD' in rel:
        print('  %-44s %-34s %s' % (rel, script, args))


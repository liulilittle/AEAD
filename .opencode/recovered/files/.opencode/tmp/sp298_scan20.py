#!/usr/bin/env python3
# SP298: still 4 scripts -- the ./scripts/ occurrences are in
# docs/build/VERIFICATION_BUILD.md, which documented_files() does NOT scan
# (it only scans README.md and docs/*.md, not docs/build/).
# So there are TWO defects: (1) \b blocks ./scripts/, (2) documented_files()
# misses docs/build/ (and docs/guide/, docs/api/).
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-args.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
print('documented_files:')
for f in g.documented_files():
    print('  ' + f)


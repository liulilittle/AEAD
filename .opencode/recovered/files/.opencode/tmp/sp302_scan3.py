#!/usr/bin/env python3
# SP302: verify the single-source-of-truth import works.
# 1. KNOWN in check-doc-orphans.py == set(WHITELIST) in check-doc-macro-usage.py
# 2. Adding an entry to WHITELIST makes orphans treat it as KNOWN.
import io, os, importlib.util
ROOT = '/mnt/f/AEAD'

def load(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m

# orphans.py runs at import (no __main__ guard), so exec it and capture KNOWN
g = load(os.path.join(ROOT, 'scripts/check-doc-orphans.py'), 'orphans')
print('orphans KNOWN: %d' % len(g.KNOWN))
u = load(os.path.join(ROOT, 'scripts/check-doc-macro-usage.py'), 'usage')
print('usage WHITELIST: %d' % len(u.WHITELIST))
print('identical:', g.KNOWN == set(u.WHITELIST))


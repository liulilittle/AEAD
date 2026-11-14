#!/usr/bin/env python3
# SP302: compare check-doc-orphans.py KNOWN vs check-doc-macro-usage.py WHITELIST.
import io, os, re
ROOT = '/mnt/f/AEAD'

def extract_set(path, varname):
    s = io.open(path, encoding='utf-8', newline='').read()
    m = re.search(r'%s\s*=\s*\{([^}]*)\}' % varname, s, re.S)
    if not m:
        return None
    return set(re.findall(r"'([A-Z][A-Z0-9_]*)'", m.group(1)))

orphans_known = extract_set(os.path.join(ROOT, 'scripts/check-doc-orphans.py'), 'KNOWN')
usage_wl = extract_set(os.path.join(ROOT, 'scripts/check-doc-macro-usage.py'), 'WHITELIST')
print('check-doc-orphans.py KNOWN: %d entries' % len(orphans_known))
print('check-doc-macro-usage.py WHITELIST: %d entries' % len(usage_wl))
print()
print('=== in orphans KNOWN but NOT in usage WHITELIST ===')
for n in sorted(orphans_known - usage_wl):
    print('  ' + n)
print('=== in usage WHITELIST but NOT in orphans KNOWN ===')
for n in sorted(usage_wl - orphans_known):
    print('  ' + n)
print()
print('identical:', orphans_known == usage_wl)


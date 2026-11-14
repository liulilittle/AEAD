#!/usr/bin/env python3
# SP324: find the suite SELECTION path and whether it refuses deprecated suites.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'src/modes/aead_tls*.c')) + \
         glob.glob(os.path.join(ROOT, 'src/modes/aead_tls*.h')):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    for i, line in enumerate(s.splitlines()):
        if re.search(r'(select|negotiat|choose|pick).*suite|suite.*(select|negotiat|choose)', line, re.I):
            print('  %-44s %4d: %s' % (os.path.relpath(p, ROOT), i + 1, line.strip()[:95]))


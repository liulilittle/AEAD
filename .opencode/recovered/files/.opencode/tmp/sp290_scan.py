#!/usr/bin/env python3
# SP290: check-doc-macro-usage.py blind spots:
#  (1) all_text() scans src/tests/bench/docs/scripts -- does it miss any
#      directory where a macro could be used?
#  (2) macro_defs() scans include/aead/*.h -- does it miss the top-level
#      include/aead.h or other headers?
#  (3) The "used" check skips the macro's own header (basename == hdr) -- but
#      a macro used in ANOTHER header of the same basename?  No, basenames
#      are unique.
#  (4) A macro used only in a .inc file inside src/ -- is .inc scanned?
import io, os, re
ROOT = '/mnt/f/AEAD'
# (1) what directories exist at ROOT?
print('=== ROOT dirs ===')
for d in sorted(os.listdir(ROOT)):
    p = os.path.join(ROOT, d)
    if os.path.isdir(p) and not d.startswith('.') and d not in ('build', 'build-deliver', 'CMakeFiles'):
        print('  ' + d)
print()
# (4) .inc files in src/
print('=== .inc files under src/ ===')
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'src')):
    for fn in sorted(filenames):
        if fn.endswith('.inc'):
            print('  ' + os.path.relpath(os.path.join(dirpath, fn), ROOT))


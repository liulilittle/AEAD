#!/usr/bin/env python3
# SP324: does any code path REFUSE a suite based on its status?  Search for
# callers that branch on AEAD_TLS_STATUS_DEPRECATED / DISCOURAGED.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'src/**/*.c'), recursive=True) + \
         glob.glob(os.path.join(ROOT, 'src/**/*.h'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    for i, line in enumerate(s.splitlines()):
        if re.search(r'(STATUS_DEPRECATED|STATUS_DISCOURAGED)', line) and \
           re.search(r'(if|return|reject|refus|!=|==)', line):
            print('  %-44s %4d: %s' % (os.path.relpath(p, ROOT), i + 1, line.strip()[:95]))


#!/usr/bin/env python3
# SP328: is there an async-usability build with examples?
import io, os, glob
ROOT = '/mnt/f/AEAD'
for d in glob.glob(os.path.join(ROOT, 'build/*async*')):
    if os.path.isdir(d):
        cache = os.path.join(d, 'CMakeCache.txt')
        if os.path.isfile(cache):
            s = io.open(cache, encoding='utf-8', errors='replace').read()
            for line in s.splitlines():
                if 'AEAD_BUILD_ASYNC' in line:
                    print('%-40s %s' % (os.path.relpath(d, ROOT), line.strip()))
        # find async example binaries
        for dirpath, dirnames, filenames in os.walk(d):
            for f in filenames:
                if f.startswith('async_') and os.access(os.path.join(dirpath, f), os.X_OK):
                    print('    binary: ' + os.path.relpath(os.path.join(dirpath, f), ROOT))


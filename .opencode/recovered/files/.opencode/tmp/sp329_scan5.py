#!/usr/bin/env python3
# SP329: run the async echo client+server pair (integration test).
import io, os, subprocess, time
ROOT = '/mnt/f/AEAD'
d = os.path.join(ROOT, 'build/async-usability/examples/async')
print('=== binaries ===')
for f in sorted(os.listdir(d)):
    if os.access(os.path.join(d, f), os.X_OK) and not f.endswith(('.o', '.d')):
        print('  ' + f)


#!/usr/bin/env python3
# SP299: the gate reads `--only='smoke'` as the VALUE of --only, and the
# validator says --only takes a positive integer (from `[ "$VAR" -eq ... ]`).
# But is `--only` really a positive-int flag?  Inspect qemu-matrix.sh.
import io
p = '/mnt/f/AEAD/scripts/qemu-matrix.sh'
for i, line in enumerate(io.open(p, encoding='utf-8', errors='replace').read().splitlines()):
    if '--only' in line or '--log' in line or 'smoke' in line:
        print('%4d: %s' % (i + 1, line))


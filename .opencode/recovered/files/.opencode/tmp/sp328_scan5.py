#!/usr/bin/env python3
import io
s = io.open('/tmp/async.log', encoding='utf-8', errors='replace').read()
lines = s.strip().splitlines()
print('lines: %d' % len(lines))
for l in lines[-12:]:
    print('  ' + l[:120])


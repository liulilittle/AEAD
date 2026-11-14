#!/usr/bin/env python3
# SP329: what do the 4 async examples do (head of each file)?
import io, os
ROOT = '/mnt/f/AEAD'
for name in ['async_echo_client.cpp', 'async_echo_server.cpp',
             'async_file_encrypt.cpp', 'async_stream_tls.cpp']:
    p = os.path.join(ROOT, 'examples/async', name)
    s = io.open(p, encoding='utf-8', errors='replace').read()
    lines = s.splitlines()
    print('=== %s (%d lines) ===' % (name, len(lines)))
    for l in lines[:40]:
        print('  ' + l[:100])
    print()


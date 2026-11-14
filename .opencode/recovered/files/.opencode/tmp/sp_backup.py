#!/usr/bin/env python3
import shutil, datetime, os
root = '/mnt/f/AEAD'
files = [
    'src/core/aead_internal.h',
    'src/core/aead_api_internal.h',
    'src/core/aead_key.c',
    'src/core/aead_core.c',
    'src/aead/aead_common.c',
]
ts = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
bakdir = os.path.join(root, '.opencode', 'backups')
os.makedirs(bakdir, exist_ok=True)
for f in files:
    src = os.path.join(root, f)
    dst = os.path.join(bakdir, os.path.basename(f) + '.' + ts)
    shutil.copy2(src, dst)
    print(dst)


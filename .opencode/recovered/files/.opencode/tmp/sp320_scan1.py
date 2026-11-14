#!/usr/bin/env python3
# SP320: check QEMU availability and the matrix prerequisites.
import io, os, subprocess, shutil

ROOT = '/mnt/f/AEAD'
for exe in ['qemu-x86_64', 'qemu-aarch64', 'qemu-arm']:
    p = shutil.which(exe)
    print('%-14s %s' % (exe, p or '(missing)'))

# build dirs
for d in ['build/wsl-release-native', 'build/wsl-release-aarch64', 'build/arm-native']:
    p = os.path.join(ROOT, d)
    print('%-34s %s' % (d, 'exists' if os.path.isdir(p) else 'missing'))

# test binaries
for b in ['tests/aead/test_aead_gcm', 'tests/api/test_api_core']:
    for d in ['build/wsl-release-native']:
        p = os.path.join(ROOT, d, b)
        print('%-50s %s' % (os.path.relpath(p, ROOT), 'exists' if os.path.isfile(p) else 'missing'))


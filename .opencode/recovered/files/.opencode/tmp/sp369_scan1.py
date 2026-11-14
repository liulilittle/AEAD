#!/usr/bin/env python3
# SP369: audit aead_backend_hooks.c invariants.
# 1. counter table size == AEAD_BACKEND_COUNT
# 2. note_use clamps out-of-range id to AUTO (index 0), never OOB
# 3. poison id 0xFF is outside the table
# 4. force_poison behaviour is opt-in (AEAD_ENABLE_TEST_HOOKS)
import io, os, re
ROOT = '/mnt/f/AEAD'
h = io.open(os.path.join(ROOT, 'src/core/aead_backend_hooks.c'), encoding='utf-8', errors='replace').read()
hdr = io.open(os.path.join(ROOT, 'include/aead/aead_cpu.h'), encoding='utf-8', errors='replace').read()
common = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()

# AEAD_BACKEND_COUNT value
cb = re.search(r'AEAD_BACKEND_COUNT\s*=\s*(\d+)', common)
count = int(cb.group(1))
print('AEAD_BACKEND_COUNT = %d' % count)

# table declaration
tbl = re.search(r'g_use_counts\[\(size_t\)AEAD_BACKEND_COUNT\]', h)
print('counter table uses AEAD_BACKEND_COUNT: %s' % bool(tbl))

# note_use clamp
nu = re.search(r'aead_backend_note_use\(aead_backend backend\)\s*\{(.*?)\n\}', h, re.S)
body = nu.group(1)
clamp = re.search(r'id >= \(unsigned\)AEAD_BACKEND_COUNT', body)
to_auto = re.search(r'id = \(unsigned\)AEAD_BACKEND_AUTO', body)
print('note_use clamps OOB id: %s' % bool(clamp))
print('note_use maps OOB to AUTO: %s' % bool(to_auto))

# poison id
ph = re.search(r'AEAD_BACKEND_POISON\s+(0x[0-9A-Fa-f]+)u', hdr)
poison_id = int(ph.group(1), 16)
print('AEAD_BACKEND_POISON = 0x%X (%d)' % (poison_id, poison_id))
print('poison outside table: %s' % (poison_id >= count))

# force_poison opt-in
fp = re.search(r'aead_backend_force_poison\(void\)\s*\{(.*?)\n\}', h, re.S)
fbody = fp.group(1)
optin = 'AEAD_ENABLE_TEST_HOOKS' in fbody
ns = 'AEAD_ERR_NOT_SUPPORTED' in fbody
print('force_poison opt-in guard: %s' % optin)
print('force_poison NOT_SUPPORTED without hooks: %s' % ns)

# use_counts returns table unconditionally
uc = re.search(r'aead_backend_use_counts\(void\)\s*\{(.*?)\n\}', h, re.S)
ubody = uc.group(1)
uncond = 'AEAD_ENABLE_TEST_HOOKS' not in ubody
print('use_counts unconditional: %s' % uncond)

# atomic increment guard
atom = '__atomic_add_fetch' in body
relaxed = '__ATOMIC_RELAXED' in body
print('atomic increment: %s (RELAXED=%s)' % (atom, relaxed))

# poison_armed / disarm pairing
pa = re.search(r'aead_backend_poison_armed\(void\)\s*\{(.*?)\n\}', h, re.S)
pd = re.search(r'aead_backend_poison_disarm\(void\)\s*\{(.*?)\n\}', h, re.S)
print('poison_armed exists: %s' % bool(pa))
print('poison_disarm exists: %s' % bool(pd))


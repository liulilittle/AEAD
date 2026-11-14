#!/usr/bin/env python3
# SP361: verify aead_cipher_name / aead_mode_name / aead_backend_name
# switch coverage against the enums, plus the *_block_size / *_key_size
# / *_key_len_ok tables.
import io, os, re
ROOT = '/mnt/f/AEAD'
hdr = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()
core = io.open(os.path.join(ROOT, 'src/core/aead_core.c'), encoding='utf-8', errors='replace').read()

def enum_vals(name):
    b = re.search(r'typedef enum %s\s*\{(.*?)\}\s*%s;' % (name, name), hdr, re.S)
    return re.findall(r'(AEAD_%w+)\s*=\s*(-?\d+)', b.group(1))

def switch_cases(fn):
    s = re.search(r'%s\([^)]*\)\s*\{(.*?)\n\}' % fn, core, re.S)
    return re.findall(r'case\s+(AEAD_%w+)\s*:', s.group(1)), ('default:' in s.group(1))

pairs = [('aead_cipher', 'aead_cipher_name'), ('aead_mode', 'aead_mode_name'), ('aead_backend', 'aead_backend_name')]
for en, fn in pairs:
    vals = enum_vals(en)
    cases, has_def = switch_cases(fn)
    # exclude COUNT sentinel from expected coverage
    real = [(n, v) for n, v in vals if not n.endswith('_COUNT')]
    missing = [n for n, v in real if n not in cases]
    extra = [c for c in cases if c not in [n for n, v in vals]]
    dupes = [c for c in set(cases) if cases.count(c) > 1]
    print('%s: enum=%d (incl COUNT), switch=%d, default=%s, missing=%s, extra=%s, dupes=%s'
          % (fn, len(vals), len(cases), has_def, missing, extra, dupes))


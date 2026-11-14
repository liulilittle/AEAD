#!/usr/bin/env python3
# SP371: audit aead_cpu_apply_env / aead_cpu_env_status consistency.
# Model: env sets g_forced and g_env_status. resolve() reads env_status and
# refuses when it is not OK. Check every env outcome maps to a consistent
# (g_forced, g_env_status, resolve_behaviour) triple.
import io, os, re
ROOT = '/mnt/f/AEAD'
cpu = io.open(os.path.join(ROOT, 'src/core/aead_cpu.c'), encoding='utf-8', errors='replace').read()

# apply_env body
ae = re.search(r'aead_cpu_apply_env\(uint32_t features\)\s*\{(.*?)\n\}', cpu, re.S)
body = ae.group(1)
print('=== aead_cpu_apply_env outcomes ===')
# outcome 1: name NULL/empty -> return (no change)
print('1. name NULL/empty -> return (g_forced/g_env_status unchanged)')
# outcome 2: parse fail -> FORCE_BAD + BACKEND_UNAVAILABLE
m2 = re.search(r'aead_parse_backend\(name, &backend\) != AEAD_OK.*?'
               r'g_forced = \(uint32_t\)AEAD_FORCE_BAD;', body, re.S)
print('2. parse fail -> g_forced=FORCE_BAD (found: %s)' % bool(m2))
# outcome 3: AUTO -> return
print('3. backend==AUTO -> return (no change)')
# outcome 4: not supported/compiled -> FORCE_BAD + BACKEND_UNAVAILABLE
m4 = re.search(r'!aead_cpu_supports\(features, backend\).*?'
               r'g_forced = \(uint32_t\)AEAD_FORCE_BAD;', body, re.S)
print('4. not supported -> g_forced=FORCE_BAD (found: %s)' % bool(m4))
# outcome 5: success -> g_forced=backend
m5 = re.search(r'g_forced = \(uint32_t\)backend;', body)
print('5. success -> g_forced=backend (found: %s)' % bool(m5))

# env_status getter
es = re.search(r'aead_cpu_env_status\(void\)\s*\{(.*?)\n\}', cpu, re.S)
ebody = es.group(1)
print()
print('=== aead_cpu_env_status ===')
print('init check: %s' % ('aead_cpu_init()' in ebody))
print('returns g_env_status: %s' % ('g_env_status' in ebody))

# resolve reads env_status
disp = io.open(os.path.join(ROOT, 'src/core/aead_dispatch.c'), encoding='utf-8', errors='replace').read()
rs = re.search(r'aead_backend_resolve\(aead_backend requested, aead_backend \*out\)\s*\{(.*?)\n\}', disp, re.S)
rbody = rs.group(1)
print()
print('=== aead_backend_resolve env handling ===')
print('reads env_status: %s' % ('aead_cpu_env_status()' in rbody))
print('refuses on env error: %s' % ('AEAD_ERR_BACKEND_UNAVAILABLE' in rbody))
# check ordering: env check before requested handling
env_pos = rbody.find('aead_cpu_env_status()')
req_pos = rbody.find('requested != AEAD_BACKEND_AUTO')
print('env check before requested branch: %s' % (env_pos < req_pos))

# AEAD_FORCE_BAD value
bad = re.search(r'#define\s+AEAD_FORCE_BAD\s+(0x[0-9A-Fa-f]+|\d+)', cpu)
print()
print('AEAD_FORCE_BAD = %s' % (bad.group(1) if bad else 'NOT FOUND'))
# forced_get handles FORCE_BAD -> AUTO
fg = re.search(r'aead_cpu_forced_get\(void\)\s*\{(.*?)\n\}', cpu, re.S)
fgbody = fg.group(1)
print('forced_get maps FORCE_BAD -> AUTO: %s' % ('AEAD_FORCE_BAD' in fgbody and 'AEAD_BACKEND_AUTO' in fgbody))


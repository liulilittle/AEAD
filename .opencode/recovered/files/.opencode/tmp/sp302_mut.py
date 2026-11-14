#!/usr/bin/env python3
# SP302: mutation test for check-doc-orphans.py single-source whitelist import.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-orphans.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp302_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: hardcoded KNOWN (old defect -- duplicated knowledge).
# Replace the import block (from the sys.path line through KNOWN = set(WHITELIST))
# with a hardcoded set.
start = orig.index('sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))')
end = orig.index('KNOWN = set(WHITELIST)') + len('KNOWN = set(WHITELIST)')
hardcoded = (
    "KNOWN = {'AEAD_AES_BCAST_BYTES', 'AEAD_ARIA_KEY_PAD_BYTES', "
    "'AEAD_ARIA_MAX_KEY_SIZE', 'AEAD_HKDF_MAX_OUT_BYTES', 'AEAD_HMAC_CTX_ALIGN', "
    "'AEAD_POLY1305_KEY_BYTES', 'AEAD_POLY1305_TAG_BYTES', "
    "'AEAD_TLS13_SCHEDULE_ALIGN', 'AEAD_TLS_HRR_RANDOM_BYTES', "
    "'AEAD_TLS_HS_MSG_HELLO_REQUEST'}"
)
mut = orig[:start] + hardcoded + orig[end:]
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: hardcoded KNOWN (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


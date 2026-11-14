#!/usr/bin/env python3
# SP380: verify every aead_hdr_init call site passes a kind matching the
# context type it initialises.
import io, os, re
ROOT = '/mnt/f/AEAD'
calls = []
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'aead_hdr_init' not in s:
            continue
        for i, line in enumerate(s.splitlines(), 1):
            if 'aead_hdr_init' in line and not line.strip().startswith('*') and not line.strip().startswith('/*'):
                calls.append((p.replace(ROOT + '/', ''), i, line.strip()))
print('aead_hdr_init call sites: %d' % len(calls))
print()
# expected kind per context variable
expected = {
    's': 'AEAD_CTX_KIND_GCM_STREAM',      # gcm
    's': 'AEAD_CTX_KIND_CCM_STREAM',      # ccm
    's': 'AEAD_CTX_KIND_EAX_STREAM',
    's': 'AEAD_CTX_KIND_OCB_STREAM',
    's': 'AEAD_CTX_KIND_CCP_STREAM',
    'ctx': 'AEAD_CTX_KIND_CHACHA20',
    'key_ctx': 'AEAD_CTX_KIND_KEY',
}
for rel, i, line in calls:
    # extract the first argument after the variable: pattern "aead_hdr_init(var, KIND"
    m = re.search(r'aead_hdr_init\(\s*(\w+)\s*,\s*(AEAD_CTX_KIND_\w+)', line)
    if m:
        var, kind = m.group(1), m.group(2)
        print('  %-32s:%-5d var=%-8s kind=%s' % (rel, i, var, kind))
    else:
        # multi-line: take the kind from the same or next line
        m2 = re.search(r'aead_hdr_init\(\s*(\w+)', line)
        var = m2.group(1) if m2 else '?'
        print('  %-32s:%-5d var=%-8s kind=? (multi-line)' % (rel, i, var))


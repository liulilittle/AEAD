#!/usr/bin/env python3
# SP250: verify each documented --target name against the configured tree,
# ignoring line-continuation artifacts like "cd /mnt/f/AEAD".
import os, re, io

ROOT = '/mnt/f/AEAD'
ninja = os.path.join(ROOT, 'build/wsl-release-native/build.ninja')
txt = io.open(ninja, encoding='utf-8', errors='replace').read()
known = set()
for m in re.finditer(r'^build\s+([^\s:]+):', txt, re.M):
    known.add(os.path.basename(m.group(1)))

# The documented targets from docs/performance.md and docs/perf-floor-gate.md
doc_targets = {
    'docs/performance.md': ['bench_digest', 'bench_x86', 'bench_mlkem', 'bench_mldsa'],
    'docs/perf-floor-gate.md': [
        'test_digest_kat', 'test_digest_segment', 'test_modes_modes',
        'test_aead_gcm', 'test_aead_ccp', 'test_tls_record',
        'test_aead_backend_parity', 'test_soft_aes', 'test_soft_sm4',
        'test_x86_backend', 'bench_x86', 'bench_digest'],
}

for doc, tgs in doc_targets.items():
    print('=== %s ===' % doc)
    for tg in tgs:
        print('  %-28s %s' % (tg, 'OK' if tg in known else 'MISSING'))


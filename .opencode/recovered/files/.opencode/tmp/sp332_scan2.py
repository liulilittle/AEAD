#!/usr/bin/env python3
import io, os, re
ROOT = '/mnt/f/AEAD'
orphans = [
    'scripts/assert-floor-headroom-selftest.py',
    'scripts/assert-relative-baseline-selftest.py',
    'scripts/assert-relative-baseline.py',
    'scripts/calibrate-digest-ref-selftest.py',
    'scripts/calibrate-digest-ref.py',
    'scripts/check-floor-model.py',
    'scripts/check-missing.sh',
    'scripts/check-text-encoding.py',
    'scripts/digest-ship-check.sh',
    'scripts/docgate_common.py',
    'scripts/floor-model/aes128gcm_arm.py',
    'scripts/floor-model/arm_costs.py',
    'scripts/floor-model/sha512_floor.py',
    'scripts/floor-model/x86_costs.py',
    'scripts/gen-kats.py',
    'scripts/gen_des_sbox_variants.py',
    'scripts/gen_ed25519_base_table.py',
    'scripts/gen_ed25519_vectors.py',
    'scripts/install-consume-selftest.sh',
    'scripts/isa-dead-kernel-selftest.py',
    'scripts/isa-dead-kernel.py',
    'scripts/isa-kernel-census.py',
    'scripts/tls1011-interop.sh',
    'scripts/tls12-psk-interop.sh',
    'scripts/write-floor-baseline.py',
]
for s in orphans:
    p = os.path.join(ROOT, s)
    txt = io.open(p, encoding='utf-8', errors='replace').read()
    is_gate = bool(re.search(r'(PASS|FAIL|RESULT|selftest|self-test)', txt, re.I))
    is_gen = bool(re.search(r'(generate|gen_|write.*file)', txt, re.I))
    kind = 'GATE' if is_gate else ('GEN' if is_gen else 'HELPER')
    print('%-50s %s' % (s, kind))


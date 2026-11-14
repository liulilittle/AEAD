import io, os, re

ROOT = '/mnt/f/AEAD'
doc = io.open(os.path.join(ROOT, 'docs', 'perf-floor-gate.md'),
              encoding='utf-8', errors='replace').read()
gate = io.open(os.path.join(ROOT, 'scripts', 'perf-floor-gate.sh'),
               encoding='utf-8', errors='replace').read()

# Doc's declared floors (the PERF_FLOOR_* = value block).
doc_floors = dict(re.findall(r'^(PERF_FLOOR_[A-Z0-9_]+)=([\d.]+)\s*$', doc, re.M))
print('=== doc floors (%d) ===' % len(doc_floors))
for k in sorted(doc_floors):
    print('  %-26s %s' % (k, doc_floors[k]))

# The gate's floor_for() case values.
gate_floors = dict(re.findall(r'^\s*(?:PERF_FLOOR_)?([A-Z0-9_]+)\)\s*printf \'([\d.]+)\'', gate, re.M))
print()
print('=== gate floors (%d) ===' % len(gate_floors))
for k in sorted(gate_floors):
    print('  %-26s %s' % (k, gate_floors[k]))

print()
print('=== comparison ===')
# map gate case labels to PERF_FLOOR names
name_map = {
    'aes-128-ctr': 'PERF_FLOOR_AES_128_CTR',
    'ghash': 'PERF_FLOOR_GHASH',
    'poly1305': 'PERF_FLOOR_POLY1305',
    'sm4-ctr': 'PERF_FLOOR_SM4_CTR',
    'sha-512': 'PERF_FLOOR_SHA_512',
    'sha3-256': 'PERF_FLOOR_SHA3_256',
    'sha3-512': 'PERF_FLOOR_SHA3_512',
    'blake2b': 'PERF_FLOOR_BLAKE2B',
}
diff = 0
for label, name in name_map.items():
    d = doc_floors.get(name)
    g = gate_floors.get(label.upper()) or gate_floors.get(label)
    if d is None or g is None:
        print('  %-26s doc=%-8s gate=%-8s MISSING' % (name, d, g))
        diff += 1
        continue
    if abs(float(d) - float(g)) < 1e-9:
        print('  %-26s doc=%-8s gate=%-8s MATCH' % (name, d, g))
    else:
        print('  %-26s doc=%-8s gate=%-8s *** DIFFERS ***' % (name, d, g))
        diff += 1
print()
print('differences: %d' % diff)


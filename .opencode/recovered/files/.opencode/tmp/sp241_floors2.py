import io, os, re

ROOT = '/mnt/f/AEAD'
doc = io.open(os.path.join(ROOT, 'docs', 'perf-floor-gate.md'),
              encoding='utf-8', errors='replace').read()
gate = io.open(os.path.join(ROOT, 'scripts', 'perf-floor-gate.sh'),
               encoding='utf-8', errors='replace').read()

doc_floors = dict(re.findall(r'^(PERF_FLOOR_[A-Z0-9_]+)=([\d.]+)\s*$', doc, re.M))

# gate: label) printf 'V' ;;
gate_floors = {}
for m in re.finditer(r'^\s*([a-z0-9-]+)\)\s*printf \'([\d.]+)\'', gate, re.M):
    gate_floors[m.group(1)] = m.group(2)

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

print('doc floors: %d, gate floors: %d' % (len(doc_floors), len(gate_floors)))
print()
diff = 0
for label, name in name_map.items():
    d = doc_floors.get(name)
    g = gate_floors.get(label)
    if d is None or g is None:
        print('  %-26s doc=%-9s gate=%-9s MISSING' % (name, d, g))
        diff += 1
        continue
    if abs(float(d) - float(g)) < 1e-9:
        print('  %-26s doc=%-9s gate=%-9s MATCH' % (name, d, g))
    else:
        print('  %-26s doc=%-9s gate=%-9s *** DIFFERS ***' % (name, d, g))
        diff += 1
print()
print('differences: %d' % diff)

# Also: does the doc list every primitive the gate measures?
allp = re.search(r'ALL_PRIMITIVES=\(([^)]*)\)', gate)
print()
print('gate ALL_PRIMITIVES: %s' % (allp.group(1) if allp else '(not found)'))
doc_prims = sorted(set(re.findall(r'^\s*([a-z0-9-]+)\)\s*printf', gate, re.M)))
print('gate case labels:    %s' % ' '.join(doc_prims))


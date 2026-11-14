import io, os, re
ROOT = '/mnt/f/AEAD'
# Verify the sha3 probe's reading matches the floor-model text it supports.
probe = io.open(os.path.join(ROOT, 'build', 'sp239-run2-sha3-permutation-probe.log'),
                encoding='utf-8', errors='replace').read()
print('=== sha3 probe actual output ===')
for line in probe.splitlines():
    if re.search(r'ticks|perm|median|bmi|avx512', line, re.I):
        print('  ' + line.strip()[:110])

gate = io.open(os.path.join(ROOT, 'scripts', 'perf-floor-gate.sh'),
               encoding='utf-8', errors='replace').read()
i = gate.find('sha3-256)')
seg = gate[i:i + 2000]
m = re.search(r'(\d{3})\s*-\s*(\d{3})\s*ticks/perm.*?median\s*(\d+)', seg)
print()
print('=== floor-model text claim ===')
if m:
    print('  text range: %s-%s ticks/perm, median %s' % m.groups())
else:
    print('  (pattern not matched; showing raw)')
    print('  ' + ' '.join(seg.split())[:400])


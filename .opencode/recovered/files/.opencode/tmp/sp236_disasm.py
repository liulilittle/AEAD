import subprocess, re, os
ROOT = '/mnt/f/AEAD'
# Find the object that defines the AVX-512VL x4 kernel and disassemble it.
out = subprocess.run(['bash','-c',
  'cd /mnt/f/AEAD/build/wsl-release-native && find . -name "pq_keccak_avx512vl.c.o" | head -1'],
  capture_output=True, text=True).stdout.strip()
print('obj:', out)
if out:
    d = subprocess.run(['bash','-c',
      'objdump -d /mnt/f/AEAD/build/wsl-release-native/%s' % out],
      capture_output=True, text=True).stdout
    ops = {}
    for line in d.splitlines():
        m = re.search(r'\b(v[a-z0-9]{2,})\b', line)
        if m:
            ops[m.group(1)] = ops.get(m.group(1), 0) + 1
    for k in sorted(ops, key=lambda x: -ops[x])[:20]:
        print('  %-14s %d' % (k, ops[k]))


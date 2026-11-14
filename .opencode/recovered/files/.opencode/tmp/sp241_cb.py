import io, os, re

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, '.opencode/tmp', 'bench_ratio.sh')
s = io.open(p, encoding='utf-8', errors='replace').read()

# Show the exact "ours" callbacks and the size used.
print('=== callbacks ===')
for m in re.finditer(r'static void (op_\w+)\(void\)\s*\{([^}]*)\}', s):
    print('  %-10s %s' % (m.group(1), ' '.join(m.group(2).split())[:95]))
print()
print('=== size / reps constants ===')
for m in re.finditer(r'^#define\s+(\w+)\s+(\S+)', s, re.M):
    print('  %-12s %s' % (m.group(1), m.group(2)))
for m in re.finditer(r'^(static\s+)?(const\s+)?\w+\s+(SZ|REPS|pt|ct_our|ct_ossl)\s*(=\s*[^;]+)?;', s, re.M):
    print('  %s' % ' '.join(m.group(0).split())[:95])
print()
print('=== our-side calls in main ===')
for m in re.finditer(r'row\("([^"]+)"', s):
    print('  %s' % m.group(1))


#!/usr/bin/env python3
# SP272: mutation test for check-header-self-containment.sh.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-header-self-containment.sh')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp272_selftest.sh')],
                       capture_output=True, text=True, timeout=500)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out

# MUTANT A: C++ check disabled.
mut = orig.replace(
    '  # 2. C++11 standalone\n',
    '  # 2. C++11 standalone (disabled)\n  if false; then\n')
mut = mut.replace(
    '    head -8 "$OUT/$name.cpp.log"\n  fi\n\n  # 3. double include',
    '    head -8 "$OUT/$name.cpp.log"\n  fi\n  fi\n\n  # 3. double include')
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: C++ check disabled ===')
print('  selftest rc=%d' % rc)
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: double-include check disabled.
mut2 = orig.replace(
    '  # 3. double include\n',
    '  # 3. double include (disabled)\n  if false; then\n')
mut2 = mut2.replace(
    '    head -8 "$OUT/dbl_$name.c.log"\n  fi\ndone',
    '    head -8 "$OUT/dbl_$name.c.log"\n  fi\n  fi\ndone')
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: double-include check disabled ===')
print('  selftest rc=%d' % rc)
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


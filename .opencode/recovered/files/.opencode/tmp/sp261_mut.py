import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-signatures.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp261_selftest.py')],
                       capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT A: array decay disabled -> "uint8_t sig[64]" vs "uint8_t *sig" passes.
mut = orig.replace(
    "    m_arr = re.match(r'^(.*?)\\b[a-z_][a-z0-9_]*\\s*\\[[^\\]]*\\]\\s*(,?)$', p)\n"
    "    if m_arr and '*' not in m_arr.group(1):\n",
    "    m_arr = None\n"
    "    if m_arr and '*' not in m_arr.group(1):\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: array decay disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: return type ignored -> a wrong return type passes.
mut2 = orig.replace(
    "    return '%s %s(%s)' % (re.sub(r'\\s+', ' ', ret).strip(), name, ','.join(ps))",
    "    return '%s(%s)' % (name, ','.join(ps))")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: return type ignored ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: zh not checked.
mut3 = orig.replace("    for p in (en, zh):\n", "    for p in (en,):\n")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: zh not checked ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


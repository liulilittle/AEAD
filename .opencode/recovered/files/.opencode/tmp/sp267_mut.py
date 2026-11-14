import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-field-comments.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp267_selftest.py')],
                       capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT A: detached-comment detection disabled.
mut = orig.replace(
    "        for ln, line in enumerate(body.splitlines()):\n"
    "            if '/*' in line and ln not in field_comment_lines:\n"
    "                detached.append((fn, st, line.strip()[:70]))\n",
    "        pass\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: detached detection disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: field regex loses the const-pointer case -> fields miscounted.
mut2 = orig.replace(
    "    r'^[ \\t]*(?P<type>(?:const\\s+)?[A-Za-z_][A-Za-z0-9_]*)\\s+(?P<ptr>\\*?\\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\\s*(?:\\[[^\\]]*\\])?\\s*;\\s*(?:/\\*\\s*(?P<comment>.*?)\\s*\\*/)?\\s*$',",
    "    r'^[ \\t]*(?P<type>[A-Za-z_][A-Za-z0-9_]*)\\s+(?P<ptr>\\*?\\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\\s*(?:\\[[^\\]]*\\])?\\s*;\\s*(?:/\\*\\s*(?P<comment>.*?)\\s*\\*/)?\\s*$',")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: const-pointer fields dropped ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: gap report disabled.
mut3 = orig.replace(
    "            if miss:\n                gaps.append((fn, st, len(names), len(commented), miss))",
    "            if False:\n                gaps.append((fn, st, len(names), len(commented), miss))")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: gap report disabled ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


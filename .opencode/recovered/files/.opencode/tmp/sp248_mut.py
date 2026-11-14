import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-pair-consistency.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run():
    r = subprocess.run([sys.executable, G], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

rc, out = run()
print('=== GREEN ===')
print('  rc=%d' % rc)
assert rc == 0

# MUTANT: code_only returns the raw block (comments included) -> the gate would
# flag every translated pair as a difference, i.e. it becomes unusable.
mut = orig.replace("    b = re.sub(r'/\\*.*?\\*/', '', block, flags=re.S)\n    out = []",
                   "    b = block\n    out = []")
assert mut != orig, 'anchor 1 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run()
print('=== MUTANT A: comments not stripped ===')
print('  rc=%d' % rc)
print('  ' + out.strip().splitlines()[-1][:90] if out.strip() else '  (no output)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: the whitelist is ignored (always empty) -> the deliberate
# aead_tls_handshake difference is reported as a failure.
mut2 = orig.replace("            if code_only(eb[k]) != code_only(zb[k]) and k not in WHITELIST.get(stem, set()):",
                    "            if code_only(eb[k]) != code_only(zb[k]):")
assert mut2 != orig, 'anchor 2 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run()
print('=== MUTANT B: whitelist ignored ===')
print('  rc=%d' % rc)
print('  ' + (out.strip().splitlines()[-1][:90] if out.strip() else '  (no output)'))
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run()
print('=== GREEN: restored ===')
print('  rc=%d' % rc)


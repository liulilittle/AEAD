#!/usr/bin/env python3
# SP280: probe macro-usage empty reason and orphans KNOWN-not-defined.
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'

def run_with(fix, gate_path, patch):
    txt = io.open(gate_path, encoding='utf-8', newline='').read()
    mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
    mut = mut.replace(patch[0], patch[1])
    assert mut != txt, (gate_path, patch[0])
    tmp = os.path.join(fix, os.path.basename(gate_path))
    io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)
    r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
    return r.returncode, r.stdout + r.stderr

# --- macro-usage: WHITELIST entry with EMPTY reason ---
fix = tempfile.mkdtemp(prefix='sp280a-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'), exist_ok=True)
os.makedirs(os.path.join(fix, 'src'), exist_ok=True)
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write('#define AEAD_X 1\n')
rc, out = run_with(
    fix, os.path.join(ROOT, 'scripts/check-doc-macro-usage.py'),
    ("WHITELIST = {", "WHITELIST = {'AEAD_X': '',"))
print('=== macro-usage: WHITELIST entry with EMPTY reason ===')
print('  rc=%d' % rc)
print('  stdout:', out.strip().replace('\n', '\n          '))
shutil.rmtree(fix)

# --- orphans: KNOWN entry for a macro NOT defined ---
fix = tempfile.mkdtemp(prefix='sp280b-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'), exist_ok=True)
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write('#define AEAD_Y 1\n')
rc, out = run_with(
    fix, os.path.join(ROOT, 'scripts/check-doc-orphans.py'),
    ("KNOWN = {", "KNOWN = {'AEAD_Z': 1,"))
print('=== orphans: KNOWN entry for a macro NOT defined ===')
print('  rc=%d' % rc)
print('  stdout:', out.strip().replace('\n', '\n          '))
shutil.rmtree(fix)


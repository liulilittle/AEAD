import io, os, re, subprocess

ROOT = '/mnt/f/AEAD'
A = os.path.join(ROOT, 'scripts/check-doc-gates.sh')
aorig = io.open(A, encoding='utf-8', newline='').read()
H = os.path.join(ROOT, 'include/aead/aead_aead.h')
horig = io.open(H, encoding='utf-8', newline='').read()

def run_gates():
    r = subprocess.run(['bash', A], capture_output=True, text=True, timeout=500)
    return r.returncode, r.stdout + r.stderr

hmut = re.sub(r'#ifndef AEAD_AEAD_H\n#define AEAD_AEAD_H\n', '', horig, count=1)
assert hmut != horig
io.open(H, 'w', encoding='utf-8', newline='').write(hmut)
rc, out = run_gates()
print('=== control: guard removed ===')
print('  rc=%d' % rc)
print('  has FAIL (double include):', 'FAIL (double include)' in out)
print('  last lines:', out.strip().splitlines()[-3:])
io.open(H, 'w', encoding='utf-8', newline='').write(horig)


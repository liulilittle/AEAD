import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-macro-shifts.py')
orig = io.open(G, encoding='utf-8', newline='').read()
mut = orig.replace(
    "        var_shifts = [(op, amt) for op, amt in shifts\n"
    "                      if not re.fullmatch(r'\\d+', amt.strip())]\n",
    "        var_shifts = shifts\n")
assert mut != orig, 'anchor not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)

FIX = os.path.join(ROOT, '.opencode/tmp/shift-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'include/aead'))
io.open(os.path.join(FIX, 'include/aead/aead_demo.h'), 'w').write(
    '#define AEAD_DEMO_CONST(L) ((~(uint64_t)0) >> 56u)\n')
src = io.open(G, encoding='utf-8').read().replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % FIX)
io.open(os.path.join(FIX, 'gate.py'), 'w').write(src)
r = subprocess.run([sys.executable, os.path.join(FIX, 'gate.py')],
                   capture_output=True, text=True, timeout=60)
io.open(G, 'w', encoding='utf-8', newline='').write(orig)
print('mutant C output:')
print(r.stdout + r.stderr)


#!/usr/bin/env python3
# SP276: mutation test for check-doc-values.py.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-values.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp276_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: ${1:-} dispatcher form no longer recognised.
mut = orig.replace(
    "    m = re.search(r'(?:while\\s+\\[\\s+\\$#\\s+-gt\\s+0\\s+\\]\\s*;?\\s*do\\s+)?'\n"
    "                  r'case\\s+\"\\$\\{?1(?::-[^\"}]*)?\\}?\"\\s+in(.*?)esac', txt, re.S)\n",
    "    m = re.search(r'case\\s+\"\\$1\"\\s+in(.*?)esac', txt, re.S)\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: ${1:-} form not recognised ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: no-dispatcher silent pass restored.
mut2 = orig.replace(
    "        if not validators and any(a.startswith('--') for a in args):\n",
    "        if False and any(a.startswith('--') for a in args):\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: no-dispatcher silent pass restored ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: while-loop dispatcher form no longer recognised.
mut3 = orig.replace(
    "    m = re.search(r'(?:while\\s+\\[\\s+\\$#\\s+-gt\\s+0\\s+\\]\\s*;?\\s*do\\s+)?'\n"
    "                  r'case\\s+\"\\$\\{?1(?::-[^\"}]*)?\\}?\"\\s+in(.*?)esac', txt, re.S)\n",
    "    m = re.search(r'case\\s+\"\\$\\{1(?::-[^\"}]*)?\\}\"\\s+in(.*?)esac', txt, re.S)\n")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: bare $1 form not recognised ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


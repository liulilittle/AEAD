#!/usr/bin/env python3
# SP275: mutation test for check-doc-args.py.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-args.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp275_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: no-dispatcher -> silent accept (the old behaviour).
mut = orig.replace(
    "            print('FAIL %s: %s has no case \"$1\" dispatcher; %d documented '\n"
    "                  'argument(s) cannot be verified (add a dispatcher or drop '\n"
    "                  'the argument from the docs)'\n"
    "                  % (rel, script, len(args)))\n"
    "            failures += len(args)\n",
    "            checked += len(args)\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: no-dispatcher silent accept restored ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: Usage-declaration check disabled.
mut2 = orig.replace(
    "        for a in declared:\n"
    "            checked += 1\n"
    "            if not arg_accepted(a, disp, None):\n",
    "        for a in declared:\n"
    "            checked += 1\n"
    "            if False:\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: Usage-declaration check disabled ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: the ${1:-...} dispatcher form is no longer recognised.
mut3 = orig.replace(
    "                  r'case\\s+\"\\$\\{?1(?::-[^\"}]*)?\\}?\"\\s+in(.*?)esac', txt, re.S)\n",
    "                  r'case\\s+\"\\$1\"\\s+in(.*?)esac', txt, re.S)\n")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: ${1:-...} dispatcher form not recognised ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


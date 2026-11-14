#!/usr/bin/env python3
# SP299: mutation test for check-doc-values.py (recursive scan + quote strip +
# numeric-guard precedence + negation-pattern recognition).
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-values.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp299_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: top-level docs only (old defect).
mut = orig.replace(
    "    d = os.path.join(ROOT, 'docs')\n"
    "    for dirpath, dirnames, filenames in os.walk(d):\n"
    "        dirnames[:] = [x for x in dirnames if x not in ('CMakeFiles',)]\n"
    "        for f in sorted(filenames):\n"
    "            if f.endswith('.md'):\n"
    "                out.append(os.path.join(dirpath, f))\n"
    "    return out",
    "    d = os.path.join(ROOT, 'docs')\n"
    "    for f in sorted(os.listdir(d)):\n"
    "        if f.endswith('.md'):\n"
    "            out.append(os.path.join(d, f))\n"
    "    return out")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: top-level docs only (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: numeric guard precedence bug (old defect).
mut2 = orig.replace(
    "        if re.search(r'\\$\\{?%s\\}?[^\\n]*\\-eq|\\$\\{?%s\\}?[^\\n]*(\\-le|\\-ge|\\-gt|\\-lt)'\n"
    "                     % (re.escape(var), re.escape(var)), txt) or \\\n",
    "        if re.search(r'\\$\\{?%s\\}?[^\\n]*\\-eq|\\-le|\\-ge|\\-gt|\\-lt' % re.escape(var), txt) or \\\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: numeric guard precedence bug (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: remove the token-loop negation check (old defect).
mut3 = orig.replace(
    "                    if tok == \"''\" or tok.startswith('!') or tok.startswith('[!'):\n"
    "                        negation = True\n"
    "                        continue\n", "")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: no negation-pattern recognition (old defect) ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


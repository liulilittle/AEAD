#!/usr/bin/env python3
# SP284: mutation test for check-doc-api-comments.py multi-line support.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-api-comments.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp284_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: multi-line declarations not matched (the old behaviour).
mut = orig.replace(
    "DECL = re.compile(\n"
    "    r'^[ \\t]*(?:AEAD_API\\s+)[A-Za-z_][A-Za-z0-9_ \\t\\*]*?\\b([a-z_][a-z0-9_]*)\\s*\\([^;{]*\\)\\s*;',\n"
    "    re.M)\n",
    "DECL = re.compile(\n"
    "    r'^[ \\t]*(?:AEAD_API\\s+)[A-Za-z_][A-Za-z0-9_ \\t\\*]*?\\b([a-z_][a-z0-9_]*)\\s*\\([^;{]*\\)\\s*;')\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: multi-line declarations not matched ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: detached detection for multi-line declarations disabled.
mut2 = orig.replace(
    "        if start >= 2 and lines[start - 1].strip() == '' and \\\n"
    "           lines[start - 2].strip().endswith('*/') and \\\n"
    "           not lines[start - 2].strip().startswith('#'):\n",
    "        if False:\n")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: multi-line detached detection disabled ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: family chain walk-back disabled (continuation lines break the chain).
mut3 = orig.replace(
    "        decl_lines = set()\n"
    "        for m in matches:\n"
    "            for ln in range(text.count('\\n', 0, m.start()),\n"
    "                            text.count('\\n', 0, m.end()) + 1):\n"
    "                decl_lines.add(ln)\n",
    "        decl_lines = set()\n")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: family chain walk-back disabled ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


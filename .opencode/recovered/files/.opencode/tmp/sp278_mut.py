#!/usr/bin/env python3
# SP278: mutation test for check-doc-signatures.py.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-signatures.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run(['bash', os.path.join(ROOT, '.opencode/tmp/sp278_selftest.sh')],
                       capture_output=True, text=True, timeout=400)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: ghost function name silently skipped (the old behaviour).
mut = orig.replace(
    "                if n not in hdr:\n"
    "                    # The doc inlines a function the header does not declare:\n"
    "                    # a ghost.  Silently skipping it would let a stale doc\n"
    "                    # name survive forever, so FAIL and name the function.\n"
    "                    diffs.append((os.path.relpath(p, ROOT), n,\n"
    "                                  sig_of(m.group(1), m.group(2), m.group(3)),\n"
    "                                  '<not declared in any public header>'))\n"
    "                    continue\n",
    "                if n not in hdr:\n"
    "                    continue\n")
assert mut != orig, 'anchor A not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT A: ghost function name silently skipped ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B: comment stripping in the block disabled.
mut2 = orig.replace(
    "            block = strip_comments(block)\n", "")
assert mut2 != orig, 'anchor B not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut2)
rc, out = run_selftest()
print('=== MUTANT B: comment stripping disabled ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT C: code-block restriction removed (scan the whole document).
mut3 = orig.replace(
    "        for block in code_blocks(t):\n"
    "            # Strip comments from the block: a declaration that follows a\n"
    "            # comment on the next line would otherwise be matched with the\n"
    "            # comment's last word as the function name (the DECL return-type\n"
    "            # group is non-greedy and starts at the first lowercase word).\n"
    "            block = strip_comments(block)\n"
    "            for m in DECL.finditer(block):\n",
    "        for m in DECL.finditer(t):\n")
assert mut3 != orig, 'anchor C not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut3)
rc, out = run_selftest()
print('=== MUTANT C: code-block restriction removed ===')
print('  selftest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


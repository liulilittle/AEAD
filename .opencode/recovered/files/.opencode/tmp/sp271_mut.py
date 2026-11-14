import io, os, subprocess, sys

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-internal-comments.py')
orig = io.open(G, encoding='utf-8', newline='').read()

def run_selftest():
    r = subprocess.run([sys.executable, os.path.join(ROOT, '.opencode/tmp/sp270_selftest.py')],
                       capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

rc, out = run_selftest()
print('=== GREEN ===')
print('  selftest rc=%d' % rc)
assert rc == 0

# MUTANT D: ALL preprocessor lines skipped (the old ambiguous rule) ->
# a function after #define looks covered.
mut = orig.replace(
    "                m = re.match(r'#\\s*(if|ifdef|ifndef|else|elif|endif)\\b', s)\n"
    "                if m:\n"
    "                    j -= 1\n"
    "                    continue\n",
    "                if s.startswith('#'):\n"
    "                    j -= 1\n"
    "                    continue\n")
assert mut != orig, 'anchor D not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
rc, out = run_selftest()
print('=== MUTANT D: all # lines skipped ===')
print('  selftest rc=%d' % rc)
for l in out.strip().splitlines()[-2:]:
    print('  ' + l[:95])
if rc == 0:
    print('  *** SURVIVED ***')
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_selftest()
print('=== GREEN: restored ===')
print('  selftest rc=%d' % rc)


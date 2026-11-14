#!/usr/bin/env python3
# SP248: selftest for the en/zh doc-pair gate.  Builds a temporary docs/api
# fixture with a deliberately differing pair and asserts the gate fails, then
# asserts it passes on the real tree.
import io, os, re, shutil, subprocess, sys, tempfile

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-pair-consistency.py')

def run():
    r = subprocess.run([sys.executable, GATE], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout + r.stderr

rc, out = run()
print('=== real tree ===')
print('  rc=%d' % rc)
print('  ' + out.strip().splitlines()[-1][:90])
assert rc == 0, 'real tree must pass'

# Now build a fixture with a drift and point the gate at it.
FIX = os.path.join(ROOT, '.opencode/tmp/doc-pair-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'docs/api'))

EN = '''# demo

```c
uint64_t aead_demo_consumed(const aead_demo_ctx *ctx);
```
'''
ZH = '''# demo

```c
uint64_t aead_demo_consumed(const aeada_demo_ctx *ctx);
```
'''
io.open(os.path.join(FIX, 'docs/api/aead_demo.en.md'), 'w', encoding='utf-8').write(EN)
io.open(os.path.join(FIX, 'docs/api/aead_demo.zh.md'), 'w', encoding='utf-8').write(ZH)

# The gate hardcodes ROOT; temporarily run a copy pointed at the fixture.
src = io.open(GATE, encoding='utf-8').read()
tmp_gate = os.path.join(FIX, 'gate.py')
io.open(tmp_gate, 'w', encoding='utf-8').write(
    src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % FIX))
r = subprocess.run([sys.executable, tmp_gate], capture_output=True, text=True, timeout=120)
print('=== drift fixture ===')
print('  rc=%d' % r.returncode)
print('  ' + (r.stdout + r.stderr).strip().splitlines()[-1][:90])
assert r.returncode == 1, 'drift fixture must fail'
assert 'aead_demo' in (r.stdout + r.stderr), 'drift must name the pair'

# And a pair that differs ONLY in comments must pass.
ZH2 = '''# demo

```c
uint64_t aead_demo_consumed(const aead_demo_ctx *ctx); /* 已用字节数 */
```
'''
io.open(os.path.join(FIX, 'docs/api/aead_demo.zh.md'), 'w', encoding='utf-8').write(ZH2)
r = subprocess.run([sys.executable, tmp_gate], capture_output=True, text=True, timeout=120)
print('=== comment-only fixture ===')
print('  rc=%d' % r.returncode)
assert r.returncode == 0, 'comment-only difference must pass'

print()
print('SELFTEST: PASS')


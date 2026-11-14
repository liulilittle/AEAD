#!/usr/bin/env python3
# SP267: selftest for check-doc-field-comments.py.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-field-comments.py')
FIX = os.path.join(ROOT, '.opencode/tmp/fieldcomment-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'include/aead'))
os.makedirs(os.path.join(FIX, 'docs/api'))


def run_gate(root=None):
    src = io.open(GATE, encoding='utf-8').read()
    src = src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % (root or FIX))
    tmp = os.path.join(FIX, 'gate.py')
    io.open(tmp, 'w', encoding='utf-8').write(src)
    r = subprocess.run([sys.executable, tmp], capture_output=True, text=True, timeout=60)
    return r.returncode, r.stdout + r.stderr


def write(path, text):
    p = os.path.join(FIX, path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    io.open(p, 'w', encoding='utf-8').write(text)


def first(out, marker):
    for l in out.splitlines():
        if marker in l:
            return l.strip()
    return ''


print('=== real tree ===')
r = subprocess.run([sys.executable, GATE], capture_output=True, text=True, timeout=120)
print('  rc=%d  %s' % (r.returncode, (r.stdout + r.stderr).strip().splitlines()[-1][:70]))
assert r.returncode == 0

# 1. a trailing comment on the field line -> PASS
write('include/aead/aead_demo.h',
      'typedef struct aead_demo {\n'
      '    size_t      iv_len;         /* preferred nonce length */\n'
      '    size_t      tag_len;        /* preferred tag length */\n'
      '} aead_demo;\n')
rc, out = run_gate()
print('=== 1 trailing comments ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out
assert 'detached comment lines' in out and '0' in first(out, 'detached'), out

# 2. a detached comment inside the struct -> FAIL
write('include/aead/aead_demo.h',
      'typedef struct aead_demo {\n'
      '    /* this comment describes the struct */\n'
      '    size_t      iv_len;\n'
      '} aead_demo;\n')
rc, out = run_gate()
print('=== 2 detached comment ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 1, out
assert 'aead_demo' in out, 'the struct must be named'
assert '1' in first(out, 'detached'), out

# 3. a const-pointer field (the regex trap) -> still parsed, PASS
write('include/aead/aead_demo.h',
      'typedef struct aead_demo {\n'
      '    const char     *name;           /* IANA name */\n'
      '    const uint8_t  *data;           /* 32 bytes */\n'
      '} aead_demo;\n')
rc, out = run_gate()
print('=== 3 const-pointer fields ===')
print('  rc=%d  fields=%s' % (rc, first(out, 'fields:')))
assert rc == 0, out
assert 'fields: 2' in out, out

# 4. an array field with a comment -> PASS
write('include/aead/aead_demo.h',
      'typedef struct aead_demo {\n'
      '    uint8_t     rk[32];            /* round keys */\n'
      '} aead_demo;\n')
rc, out = run_gate()
print('=== 4 array field ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out

# 5. documented struct with un-commented fields -> reported, still PASS
write('include/aead/aead_demo.h',
      'typedef struct aead_demo {\n'
      '    size_t      a;\n'
      '    size_t      b;                /* b */\n'
      '} aead_demo;\n')
write('docs/api/aead_demo.en.md', 'typedef struct aead_demo { } aead_demo;\n')
rc, out = run_gate()
print('=== 5 documented struct gap (report only) ===')
print('  rc=%d  report=%s' % (rc, first(out, 'documented structs')))
assert rc == 0, out
assert 'aead_demo' in out, 'the gap must be reported'

print()
print('SELFTEST: PASS')


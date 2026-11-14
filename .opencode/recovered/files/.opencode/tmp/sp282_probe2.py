#!/usr/bin/env python3
# SP282: probe fields_of() -- does it silently skip fields it cannot parse?
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'

fix = tempfile.mkdtemp(prefix='sp282c-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'), exist_ok=True)
os.makedirs(os.path.join(fix, 'docs/api'), exist_ok=True)

# Header struct with a bitfield, a nested struct, and a normal field.
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    'typedef struct {\n'
    '    unsigned int a : 3;\n'
    '    struct { int x; } inner;\n'
    '    int b;\n'
    '} aead_x;\n')

# Doc struct with the SAME fields.
io.open(os.path.join(fix, 'docs/api/x.en.md'), 'w').write(
    '```c\n'
    'typedef struct {\n'
    '    unsigned int a : 3;\n'
    '    struct { int x; } inner;\n'
    '    int b;\n'
    '} aead_x;\n'
    '```\n')
io.open(os.path.join(fix, 'docs/api/x.zh.md'), 'w').write(
    '```c\n'
    'typedef struct {\n'
    '    unsigned int a : 3;\n'
    '    struct { int x; } inner;\n'
    '    int b;\n'
    '} aead_x;\n'
    '```\n')

txt = io.open(os.path.join(ROOT, 'scripts/check-doc-structs.py'), encoding='utf-8').read()
mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
io.open(os.path.join(fix, 'gate.py'), 'w', encoding='utf-8', newline='').write(mut)
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== structs: bitfield + nested struct ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().splitlines()[-2:])

# Now change ONLY the bitfield width in the doc.
io.open(os.path.join(fix, 'docs/api/x.en.md'), 'w').write(
    '```c\n'
    'typedef struct {\n'
    '    unsigned int a : 5;\n'
    '    struct { int x; } inner;\n'
    '    int b;\n'
    '} aead_x;\n'
    '```\n')
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== structs: bitfield width changed ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().splitlines()[-2:])

shutil.rmtree(fix)


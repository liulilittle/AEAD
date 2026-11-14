#!/usr/bin/env python3
# SP267: struct field-comment placement gate.
#
# Invariant: in this codebase a struct field's comment is a TRAILING comment
# on the same line as the field.  A comment line inside a struct body that is
# not on a field line is detached -- it documents nothing and drifts.
#
# The gate also REPORTS public structs (those documented in docs/api) that
# have un-commented fields, as a documentation-coverage lead list.
import io, os, re, sys

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

# A field line: [AEAD_ALIGN(...)] [type] [*] name [array] ; [optional trailing comment]
FIELD = re.compile(
    r'^[ \t]*(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    r'(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)
doc_text = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
        if fn.endswith('.md'):
            doc_text.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
            doc_text.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
                                    errors='replace').read())
all_doc = '\n'.join(doc_text)
detached = []
detached = []
fields_total = 0
structs_total = 0
structs_total = 0
for fn in sorted(os.listdir(HDR)):
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(t):
        body = m.group(2)
        structs_total += 1
        field_comment_lines = set()
        for mm in FIELD.finditer(body):
        for mm in FIELD.finditer(body):
            if mm.group('comment'):
                field_comment_lines.add(body.count('\n', 0, mm.start()))
                field_comment_lines.add(body.count('\n', 0, mm.start()))
            if '/*' in line and ln not in field_comment_lines:
            if '/*' in line and ln not in field_comment_lines:
        documented = bool(re.search(r'\b%s\b' % re.escape(st), all_doc))
        documented = bool(re.search(r'\b%s\b' % re.escape(st), all_doc))
            names = [mm.group('name') for mm in FIELD.finditer(body)]
            names = [mm.group('name') for mm in FIELD.finditer(body)]
            for mm in FIELD.finditer(body):
            for mm in FIELD.finditer(body):
                    commented.add(mm.group('name'))
            miss = [n for n in names if n not in commented]
            miss = [n for n in names if n not in commented]
                gaps.append((fn, st, len(names), len(commented), miss))
                gaps.append((fn, st, len(names), len(commented), miss))
print('=== structs scanned: %d, fields: %d ===' % (structs_total, fields_total))
print('=== structs scanned: %d, fields: %d ===' % (structs_total, fields_total))
print('=== detached comment lines (FAIL if any): %d ===' % len(detached))
    print('  %s :: %s :: %s' % (fn, st, s))
print('=== documented structs with un-commented fields (report): %d ===' % len(gaps))
print('=== documented structs with un-commented fields (report): %d ===' % len(gaps))
    print('  %-22s %-28s %d/%d commented; missing: %s'
    print('  %-22s %-28s %d/%d commented; missing: %s'
          % (fn, st, c, n, ', '.join(miss[:6])))
if detached:
if detached:
    print('RESULT: FAIL -- %d detached comment(s)' % len(detached))
    print('RESULT: FAIL -- %d detached comment(s)' % len(detached))
    sys.exit(1)
print('RESULT: PASS -- every struct comment sits on its field\'s line')
print('RESULT: PASS -- every struct comment sits on its field\'s line')

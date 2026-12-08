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

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

# A field line: [type] [*] name [array] ; [optional trailing comment]
FIELD = re.compile(
    r'^[ \t]*(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

doc_text = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in filenames:
        if fn.endswith('.md'):
            doc_text.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
                                    errors='replace').read())
all_doc = '\n'.join(doc_text)
if not doc_text:
    print('RESULT: FAIL -- no documentation text collected from %s; every coverage check would be vacuous' % DOCS)
    sys.exit(1)

detached = []
gaps = []
fields_total = 0
structs_total = 0

if not os.path.isdir(HDR):
    print('RESULT: FAIL -- header directory %s is missing; the scan is not working' % HDR)
    sys.exit(1)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(t):
        st = m.group(3)
        body = m.group(2)
        structs_total += 1
        field_comment_lines = set()
        for mm in FIELD.finditer(body):
            fields_total += 1
            if mm.group('comment'):
                field_comment_lines.add(body.count('\n', 0, mm.start()))
        for ln, line in enumerate(body.splitlines()):
            if '/*' in line and ln not in field_comment_lines:
                detached.append((fn, st, line.strip()[:70]))
        documented = bool(re.search(r'\b%s\b' % re.escape(st), all_doc))
        if documented:
            names = [mm.group('name') for mm in FIELD.finditer(body)]
            commented = set()
            for mm in FIELD.finditer(body):
                if mm.group('comment'):
                    commented.add(mm.group('name'))
            miss = [n for n in names if n not in commented]
            if miss:
                gaps.append((fn, st, len(names), len(commented), miss))

print('=== structs scanned: %d, fields: %d ===' % (structs_total, fields_total))
print('=== detached comment lines (FAIL if any): %d ===' % len(detached))
for fn, st, s in detached:
    print('  %s :: %s :: %s' % (fn, st, s))
print('=== documented structs with un-commented fields (report): %d ===' % len(gaps))
for fn, st, n, c, miss in gaps:
    print('  %-22s %-28s %d/%d commented; missing: %s'
          % (fn, st, c, n, ', '.join(miss[:6])))

if detached:
    print()
    print('RESULT: FAIL -- %d detached comment(s)' % len(detached))
    sys.exit(1)
print()
if structs_total == 0:
    print('RESULT: FAIL -- zero struct definitions scanned; the scan is not working')
    sys.exit(1)
print('RESULT: PASS -- every struct comment sits on its field\'s line')

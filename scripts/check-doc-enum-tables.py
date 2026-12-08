#!/usr/bin/env python3
# SP314: enum-member TABLE gate.
#
# `check-doc-enums.py` (SP263) validates enums inlined as C code blocks.  The
# same information is also published as Markdown tables whose first column is a
# backticked AEAD_* constant, and nothing checked those.  Round 739 found the
# first real cost of that blind spot: `docs/api/aead_digest.*.md` listed 17
# algorithms while the enum had 18 (SM3 was missing).
#
# Rules, each chosen so that a legitimate doc style cannot trip it:
#
#   1. Every constant named in a table must be defined by a header.  A row for a
#      non-existent macro is a fabricated API.  No exceptions.
#
#   2. A table that lists enum members must elide nothing: every NON-SENTINEL
#      member of that enum has to appear.  Sentinels (`*_NONE`, `*_COUNT`) may
#      be omitted -- the prose usually covers them and requiring them would
#      penalise a style choice, not catch a bug.
#
#   3. Tables that use an abbreviation (`AEAD_X_128S` ... `_256F`, `A` / `_B`)
#      are partial BY DESIGN and are skipped by rule 2.  Recognising the two
#      documented abbreivation forms keeps the gate free of false positives; a
#      table that simply forgot a row has no `...` or ` / ` in it and is still
#      caught.  This is the distinction round 739 needed: that table was a
#      plain one-row-per-algorithm list with SM3 silently absent.
#
#   4. The en and zh tables of the same doc must name the same constants.
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')

ROW = re.compile(r'^\|\s*`(AEAD_[A-Z0-9_]+)`')
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*'
    r'([A-Za-z_][A-Za-z0-9_]*)\s*;', re.S)
# An elision marker inside an otherwise-constant table row.
ELISION = re.compile(r'\.\.\.|…|`\s*/\s*`|\s/\s*_')


def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)


def is_sentinel(name):
    return name.endswith('_NONE') or name.endswith('_COUNT')


def collect_headers():
    known = set()
    enum_members = {}
    member_to_enum = {}
    if not os.path.isdir(HDR):
        print('RESULT: FAIL -- header directory %s is missing; the scan is not working' % HDR)
        sys.exit(1)
    for fn in os.listdir(HDR):
        if not fn.endswith('.h'):
            continue
        txt = strip_comments(io.open(os.path.join(HDR, fn),
                                     encoding='utf-8', errors='replace').read())
        for m in re.finditer(r'^\s*#\s*define\s+([A-Z_][A-Z0-9_]*)\b', txt, re.M):
            known.add(m.group(1))
        for m in ENUM.finditer(txt):
            members = []
            for f in m.group(2).split(','):
                f = re.sub(r'\s+', ' ', f).strip()
                if not f:
                    continue
                if '=' in f:
                    f = f.split('=', 1)[0].strip()
                members.append(f)
                known.add(f)
            enum_members[m.group(3)] = members
            for mb in members:
                member_to_enum.setdefault(mb, m.group(3))
    return known, enum_members, member_to_enum


def tables_of(path):
    out = []
    cur, cur_lines, start = [], [], 0
    lines = io.open(path, encoding='utf-8', errors='replace').read().split('\n')
    for i, ln in enumerate(lines, 1):
        m = ROW.match(ln.strip())
        if m:
            if not cur:
                start = i
            cur.append(m.group(1))
            cur_lines.append(ln)
        else:
            if len(cur) >= 2:
                out.append((start, list(cur), list(cur_lines)))
            cur, cur_lines = [], []
    if len(cur) >= 2:
        out.append((start, list(cur), list(cur_lines)))
    return out


known, enum_members, member_to_enum = collect_headers()

fails = []
per_doc = {}
if not os.path.isdir(DOCS):
    print('RESULT: FAIL -- docs directory %s is missing; the scan is not '
          'working' % DOCS)
    sys.exit(1)
files = sorted(f for f in os.listdir(DOCS) if f.endswith('.md'))
if not files:
    print('RESULT: FAIL -- zero docs found under %s; the scan is not '
          'working' % DOCS)
    sys.exit(1)

for fn in files:
    tbl = tables_of(os.path.join(DOCS, fn))
    per_doc[fn] = tbl
    for start, rows, raw in tbl:
        for c in rows:
            if c not in known:
                fails.append('%s:%d: names %s, which no header defines'
                             % (fn, start, c))
        elided = any(ELISION.search(l) for l in raw)
        if elided:
            continue
        # Check EVERY enum the table touches, not just the first: a table that
        # mixes two enums (e.g. TLS versions and record limits) would otherwise
        # have its second enum silently unchecked.
        mirrored = {}
        for c in rows:
            en = member_to_enum.get(c)
            if en is not None:
                mirrored.setdefault(en, set())
        for en in mirrored:
            listed = set(rows)
            missing = [m for m in enum_members[en]
                       if not is_sentinel(m) and m not in listed]
            if missing:
                fails.append('%s:%d: plain table mirrors %s but omits %s'
                             % (fn, start, en, ', '.join(missing)))

for fn in files:
    if not fn.endswith('.en.md'):
        continue
    zh = fn[:-6] + '.zh.md'
    if zh not in per_doc:
        continue
    if [tuple(r) for _s, r, _l in per_doc[fn]] != \
       [tuple(r) for _s, r, _l in per_doc[zh]]:
        fails.append('%s vs %s: table rows differ' % (fn, zh))

if fails:
    print('=== enum-table gate: %d problem(s) ===' % len(fails))
    for f in fails:
        print('  FAIL', f)
    sys.exit(1)

n = sum(len(v) for v in per_doc.values())
if n == 0:
    print('RESULT: FAIL -- zero enum/macro tables scanned; the scan is not working')
    sys.exit(1)
print('RESULT: PASS -- %d enum/macro tables in %d docs agree with the headers '
      'and with their zh counterpart' % (n, len(per_doc)))

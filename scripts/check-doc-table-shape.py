#!/usr/bin/env python3
# Table-shape gate: two independent ways a Markdown table row can break.
#
# Round 780 found the first defect class: seven table cells wrote `K1 || K2`
# with an unescaped bar pair.  Markdown reads `||` as two column delimiters, so
# the row rendered with more cells than the header declared and the trailing
# text fell outside the table.  Ten other rows in the same corpus already wrote
# `\|\|`, so the escape was the established convention and those seven were
# plain omissions.
#
# Two judges are kept because neither subsumes the other:
#
#   A. Column count.  Every row of a table must have as many cells as the
#      header.  Catches any cell-count drift, whatever caused it -- a stray
#      bar, an extra field, a lost separator.  Round 781 proved it is not
#      redundant by injecting a row with an extra cell and no `||`: only this
#      judge fired.
#
#   B. Unescaped doubled bar.  A `||` inside a row, outside inline code, is
#      always a rendering bug even when the cell count happens to agree (a row
#      can drop one field and gain one from the split).  Round 781 proved it is
#      not redundant by writing a row whose `||` left the cell count equal to
#      the header: only this judge fired.
#
# Fenced code is skipped: a `|` there is program text, not a table.
import io
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INLINE = re.compile(r'`[^`\n]*`')

# Only tracked content is gated: the internal notes listed in .gitignore exist
# on the author's disk but not in a clean clone, so scanning them would make the
# verdict depend on what happens to be checked out.  The authority is the git
# index (see tracked_markdown), not a list of file names -- round 794 found the
# hand-kept list had drifted into six entries, all of them already ignored.
SKIP_DIRS = {'.git', 'build', 'reports', 'superpowers', '__pycache__',
             'node_modules'}


def tracked_markdown():
    """Every tracked .md path, relative to ROOT, with forward slashes.

    Returns None when git is unavailable, so the caller can fail closed rather
    than silently scan the whole worktree.
    """
    try:
        out = subprocess.run(['git', '-C', ROOT, 'ls-files', '*.md'],
                             capture_output=True, text=True).stdout
    except OSError:
        return None
    paths = {line.strip() for line in out.splitlines() if line.strip()}
    return paths


def iter_files():
    """Every tracked Markdown file: docs/ plus the notes under src/ and tests."""
    tracked = tracked_markdown()
    if tracked is None:
        return
    for dp, dn, fn in os.walk(ROOT):
        dn[:] = [d for d in dn if d not in SKIP_DIRS and not d.startswith('.')]
        for f in fn:
            if not f.endswith('.md'):
                continue
            full = os.path.join(dp, f)
            rel = os.path.relpath(full, ROOT).replace('\\', '/')
            if rel in tracked:
                yield full


def table_blocks(path):
    """Yield (start_line, [rows]) for each contiguous pipe block."""
    rows, start = [], None
    in_fence = False
    with io.open(path, encoding='utf-8', errors='replace') as fh:
        for lineno, raw in enumerate(fh, 1):
            ln = raw.rstrip('\n')
            if ln.lstrip().startswith('```'):
                in_fence = not in_fence
                if rows:
                    yield start, rows
                    rows, start = [], None
                continue
            if in_fence:
                continue
            if ln.lstrip().startswith('|'):
                if not rows:
                    start = lineno
                rows.append(ln)
            elif rows:
                yield start, rows
                rows, start = [], None
    if rows:
        yield start, rows


def cells(row):
    return row.replace('\\|', '\u0001').count('|') - 1


def row_cells(row):
    """Every cell of a row, in order, with escaped bars kept literal."""
    body = row.replace('\\|', '\u0001').strip()
    if body.startswith('|'):
        body = body[1:]
    if body.endswith('|'):
        body = body[:-1]
    return body.split('|')


# The en and zh pages of one document translate prose, so their cells are
# almost never byte-equal. Identifier cells are the exception: a backticked
# token or a bare AEAD_* macro names an API entity and must be identical. A zh
# row that renames the constant, drops the row, or swaps two rows shifts these
# out of alignment and no existing gate notices -- the pair gate compares code
# fences and row counts only.
#
# Every column is compared, not just the first: rank tables put the value in
# column 0 and the name in column 1, and flag tables name entities in both.
BACKTICKED = re.compile(r'^`[^`]+`$')
MACRO = re.compile(r'^AEAD_[A-Z0-9_]+$')


def identifier(cell):
    c = cell.strip()
    return c if (BACKTICKED.match(c) or MACRO.match(c)) else None


def pair_fails(root, gate_module):
    """Compare identifier cells, column by column, in every en/zh table pair."""
    fails = []
    for path in sorted(gate_module.iter_files()):
        if not path.endswith('.en.md'):
            continue
        zh = path[:-len('.en.md')] + '.zh.md'
        if not os.path.isfile(zh):
            continue
        rel = os.path.relpath(path, root).replace('\\', '/')
        en_t = [r for _s, r in gate_module.table_blocks(path) if len(r) >= 2]
        zh_t = [r for _s, r in gate_module.table_blocks(zh) if len(r) >= 2]
        if len(en_t) != len(zh_t):
            fails.append('%s: table count en=%d zh=%d'
                         % (rel, len(en_t), len(zh_t)))
            continue
        for ti, (et, zt) in enumerate(zip(en_t, zh_t), 1):
            if len(et) != len(zt):
                fails.append('%s: table %d rows en=%d zh=%d'
                             % (rel, ti, len(et), len(zt)))
                continue
            for ri, (er, zr) in enumerate(zip(et, zt), 1):
                ec, zc = row_cells(er), row_cells(zr)
                if len(ec) != len(zc):
                    fails.append('%s: table %d row %d has %d cells in en, '
                                 '%d in zh' % (rel, ti, ri, len(ec), len(zc)))
                    continue
                for ci, (ece, zce) in enumerate(zip(ec, zc)):
                    ei = identifier(ece)
                    zi = identifier(zce)
                    if ei is None and zi is None:
                        continue
                    if ei != zi:
                        fails.append(
                            '%s: table %d row %d column %d names %r in en, '
                            '%r in zh' % (rel, ti, ri, ci, ei, zi))
    return fails


def main():
    col_fails, pipe_fails = [], []
    blocks = 0
    scanned = 0
    walked = set()
    for path in iter_files():
        scanned += 1
        rel = os.path.relpath(path, ROOT).replace('\\', '/')
        walked.add(rel)
        for start, rows in table_blocks(path):
            if len(rows) < 2:
                continue
            blocks += 1
            want = cells(rows[0])
            for offset, row in enumerate(rows):
                got = cells(row)
                if got != want:
                    col_fails.append(
                        '%s:%d: row has %d cells, header declares %d'
                        % (rel, start + offset, got, want))
            for offset, row in enumerate(rows):
                masked = INLINE.sub('\u0001', row)
                if '||' in masked:
                    pipe_fails.append(
                        '%s:%d: unescaped "||" inside a table row'
                        % (rel, start + offset))

    pair = pair_fails(ROOT, sys.modules[__name__])

    if scanned == 0:
        print('RESULT: FAIL -- zero Markdown files found; the walk is not working')
        return 1
    if blocks == 0:
        print('RESULT: FAIL -- zero tables scanned; the scan is not working')
        return 1

    # The files actually read must equal the files the index lists.  Without
    # this, a tracked page missing from the worktree drops out silently: round
    # 795 removed docs/guide/digests.en.md and the gate still passed at 634
    # tables in 83 files, one file short, with no complaint.
    missed = (tracked_markdown() or set()) - walked
    if missed:
        print('=== table-shape gate: scope mismatch ===')
        for p in sorted(missed):
            print('  FAIL tracked but not readable: %s' % p)
        return 1

    if col_fails or pipe_fails or pair:
        print('=== table-shape gate: %d problem(s) ==='
              % (len(col_fails) + len(pipe_fails) + len(pair)))
        for m in col_fails:
            print('  FAIL columns', m)
        for m in pipe_fails:
            print('  FAIL pipe   ', m)
        for m in pair:
            print('  FAIL pair   ', m)
        return 1
    print('RESULT: PASS -- %d tables in %d docs: every row matches its header '
          'width, no unescaped "||", and every en/zh pair names the same '
          'identifiers' % (blocks, scanned))
    return 0


if __name__ == '__main__':
    sys.exit(main())
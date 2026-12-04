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
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INLINE = re.compile(r'`[^`\n]*`')

# Only tracked content is gated.  docs/reports, docs/superpowers and
# docs/performance.md are excluded from the repository (see .gitignore), so a
# clean clone has no such files; scanning them would make the gate depend on
# whatever the author happens to keep locally.
SKIP_DIRS = {'.git', 'build', 'reports', 'superpowers', '__pycache__',
             'node_modules'}
SKIP_FILES = {'performance.md', 'perf-floor-gate.md',
              'RECOVERED_FILES.md', 'RECOVERED_SCRIPTS.md',
              'RECOVERED_TESTS.md', 'microbench_evidence.md'}


def iter_files():
    """Every tracked Markdown file: docs/ plus the notes under src/ and tests/."""
    for dp, dn, fn in os.walk(ROOT):
        dn[:] = [d for d in dn if d not in SKIP_DIRS and not d.startswith('.')]
        for f in fn:
            if f.endswith('.md') and f not in SKIP_FILES:
                yield os.path.join(dp, f)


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


def main():
    col_fails, pipe_fails = [], []
    blocks = 0
    scanned = 0
    for path in iter_files():
        scanned += 1
        rel = os.path.relpath(path, ROOT).replace('\\', '/')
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

    if scanned == 0:
        print('RESULT: FAIL -- zero Markdown files found; the walk is not working')
        return 1
    if blocks == 0:
        print('RESULT: FAIL -- zero tables scanned; the scan is not working')
        return 1
    if col_fails or pipe_fails:
        print('=== table-shape gate: %d problem(s) ==='
              % (len(col_fails) + len(pipe_fails)))
        for m in col_fails:
            print('  FAIL columns', m)
        for m in pipe_fails:
            print('  FAIL pipe   ', m)
        return 1
    print('RESULT: PASS -- %d tables in %d docs: every row matches its header '
          'width and no unescaped "||"' % (blocks, scanned))
    return 0


if __name__ == '__main__':
    sys.exit(main())
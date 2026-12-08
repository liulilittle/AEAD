#!/usr/bin/env python3
"""Every conditional skip in build-all.sh must be *recorded*, not just avoided.

build-all.sh runs stages that each represent a guarantee.  A condition that
suppresses a stage without registering it makes the summary claim a clean run
over fewer guarantees -- measured: `--quick` reported `failed: 0` while the
ASan/UBSan stage never ran and the summary did not mention it.

The rule enforced here:
  * a block gated by one of the known skip conditions must contain skip_stage,
    either in its then-branch (skip when the gate is on) or its else-branch;
  * a `echo "== skipping ..."` is rejected outright, because printing is not
    recording.

Fatal prerequisites (`exit 3` when a compiler is absent) are not skips: the run
succeeds or it does not start, so they are exempt.
"""
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TARGETS = [
    os.path.join(ROOT, 'scripts', 'build-all.sh'),
    os.path.join(ROOT, 'scripts', 'rebuild-known-trees.sh'),
]

# Conditions that suppress a guarantee rather than abort the run.
GATE_TOKENS = ('QUICK', 'RUN_QEMU', 'RUN_MSVC', 'have_qemu', 'have_clang')
# A block whose then-branch aborts the whole script is not a skip.
FATAL_RE = re.compile(r'^\s*exit\s+[1-9]', re.M)
# Recording primitives.  Each aggregate script names its own; a skip is
# recorded if the declining path updates one of these collections.
RECORD_RE = re.compile(r'\b(skip_stage\s|SKIPPED\+=|SKIP_COUNT)')

INDENT_RE = re.compile(r'^(\s*)if\s+(.*?)\s*;\s*then\s*$')

# A line that announces a skip to the operator.  Printing it is the moment the
# stage disappears from the run, so the record must be adjacent: an announced
# skip that nothing counts leaves the summary claiming coverage it does not have.
SKIP_PRINT_RE = re.compile(
    r"""(printf|echo|say|log)\b[^\n]*['"][^'"]*\bSKIP\b""")
# How far from the print the record may sit.  Two lines covers the shape
#   printf 'SKIP ...'; continue
#   SKIPPED+=("...")
LOOKAHEAD = 3

# A summary loop printing the already-recorded skips is the opposite of an
# unrecorded skip: it *is* the report.  Recognise it by the loop variable
# iterating the recorded collection, not by position.
SUMMARY_RE = re.compile(r'for\s+\w+\s+in\s+"\$\{?(SKIPPED|SKIP_)')


def block_at(lines, start):
    """Return the body text of the `if` beginning at index `start`."""
    indent = INDENT_RE.match(lines[start]).group(1)
    depth = 0
    body = []
    j = start + 1
    while j < len(lines):
        ln = lines[j]
        if re.match(r'^' + re.escape(indent) + r'if\b', ln):
            depth += 1
        elif re.match(r'^' + re.escape(indent) + r'fi\b', ln):
            if depth == 0:
                break
            depth -= 1
        body.append(ln)
        j += 1
    return '\n'.join(body), j


def scan(target):
    """Return (gated_checked, print_checked, failures, saw_gate)."""
    lines = io.open(target, encoding='utf-8').read().split('\n')
    gated_checked = 0
    print_checked = 0
    failures = 0
    saw_gate = False
    text = '\n'.join(lines)

    # If the script collects skips at all, it must render them.  A collection
    # that is filled but never printed is the same defect one level later: the
    # summary still reports a clean run over fewer guarantees.
    collects = re.search(r'\b(SKIPPED|SKIP_)\w*\+?=\(', text) or 'SKIP_COUNT' in text
    renders = SUMMARY_RE.search(text) or re.search(r'skipped:\s*%d', text)
    if collects and not renders:
        print('FAIL %s: collects skips but never renders them in a summary'
              % os.path.basename(target))
        failures += 1

    for i, ln in enumerate(lines):
        m = INDENT_RE.match(ln)
        if m:
            cond = m.group(2)
            if any(tok in cond for tok in GATE_TOKENS):
                saw_gate = True
                body, _ = block_at(lines, i)
                if not FATAL_RE.search(body):
                    gated_checked += 1
                    has_record = RECORD_RE.search(body) is not None
                    has_echo = re.search(r'echo\s+"==\s*skipping', body)
                    if has_echo:
                        print('FAIL %s:%d uses echo instead of a record: %s'
                              % (os.path.basename(target), i + 1, cond[:60]))
                        failures += 1
                    elif not has_record:
                        print('FAIL %s:%d gated block with no skip record on '
                              'the declining path: %s'
                              % (os.path.basename(target), i + 1, cond[:60]))
                        failures += 1

        # Independently: every announced SKIP must be counted nearby.  This
        # catches skips that live in a loop body or a bare `if`, which the
        # gate-token scan above never sees.
        if SKIP_PRINT_RE.search(ln) and not ln.lstrip().startswith('#'):
            # A summary rendering the recorded skips is the report itself.
            # The loop header may sit on the same line or the line before.
            ctx = '\n'.join(lines[max(0, i - 1):i + 1])
            if SUMMARY_RE.search(ctx):
                continue
            print_checked += 1
            window = '\n'.join(lines[max(0, i - LOOKAHEAD):i + 1 + LOOKAHEAD])
            if not RECORD_RE.search(window):
                print('FAIL %s:%d announces SKIP with no record within %d '
                      'lines: %s'
                      % (os.path.basename(target), i + 1, LOOKAHEAD, ln.strip()[:60]))
                failures += 1
    return gated_checked, print_checked, failures, saw_gate


def main():
    total_gated = 0
    total_prints = 0
    total_failures = 0
    for target in TARGETS:
        if not os.path.isfile(target):
            print('FAIL missing %s' % target)
            return 1
        gated, prints, failures, saw_gate = scan(target)
        name = os.path.basename(target)
        if not saw_gate and prints == 0:
            print('FAIL %s: nothing scanned -- no gate token and no SKIP '
                  'announcement matched, so this file is silently unguarded'
                  % name)
            total_failures += 1
            continue
        print('  %-32s %2d gated block(s), %2d SKIP announcement(s), %d '
              'unrecorded' % (name, gated, prints, failures))
        total_gated += gated
        total_prints += prints
        total_failures += failures

    if total_failures:
        print('RESULT: FAIL -- %d unrecorded skip path(s) (%d gated block(s), '
              '%d announcement(s))'
              % (total_failures, total_gated, total_prints))
        return 1
    print('RESULT: PASS -- %d gated block(s) and %d SKIP announcement(s) all '
          'record their skip' % (total_gated, total_prints))
    return 0


if __name__ == '__main__':
    sys.exit(main())

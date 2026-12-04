#!/usr/bin/env python3
# QEMU-model gate: the CPU list published in docs/PORTABILITY.md must match the
# arrays the matrix script actually iterates.
#
# Round 788 established the rule this file follows: a number or a list in the
# docs has to be reproducible from the tree, or it is a claim nobody checks.
# Round 789 applied it here and found the old sentence claimed "All 11 models
# pass with soft and auto (66/66)". The 66 was not reproducible: the script
# iterates every test binary, so with 91 x86 and 86 aarch64 binaries the real
# product is far larger, and no invocation documented in the repo produces 66.
# The per-run count is a function of --only/--backends, which the page did not
# state. What *is* reproducible is the model list itself, so that is what this
# gate pins, and the sentence now says only that.
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCRIPT = os.path.join(ROOT, 'scripts/qemu-matrix.sh')
DOC = os.path.join(ROOT, 'docs/PORTABILITY.md')

# The documented table lists one CPU per row, between the section heading and
# the paragraph that ends the table.
SECTION = '## 7. Tested CPU models (QEMU)'
ROW = re.compile(r'^\|\s*(x86-64|AArch64)\s*\|\s*`([^`]+)`\s*\|')


def script_cpus():
    """Parse X86_CPUS=(...) and ARM_CPUS=(...) out of the matrix script."""
    if not os.path.isfile(SCRIPT):
        return None, None
    txt = io.open(SCRIPT, encoding='utf-8', errors='replace').read()
    out = {}
    for key, name in (('x86', 'X86_CPUS'), ('arm', 'ARM_CPUS')):
        m = re.search(r'^%s=\(([^)]*)\)' % name, txt, re.M)
        if not m:
            return None, None
        out[key] = [tok for tok in m.group(1).split() if tok]
    return out.get('x86'), out.get('arm')


def documented_models():
    if not os.path.isfile(DOC):
        return None
    x86, arm = [], []
    inside = False
    for raw in io.open(DOC, encoding='utf-8', errors='replace'):
        line = raw.rstrip('\n')
        if line.startswith(SECTION):
            inside = True
            continue
        if inside and line.startswith('**'):
            break
        if not inside:
            continue
        m = ROW.match(line)
        if not m:
            continue
        (x86 if m.group(1) == 'x86-64' else arm).append(m.group(2))
    return x86, arm


def main():
    s_x86, s_arm = script_cpus()
    if s_x86 is None or s_arm is None:
        print('RESULT: FAIL -- cannot read X86_CPUS/ARM_CPUS from '
              'scripts/qemu-matrix.sh; the parser is not working')
        return 1
    d = documented_models()
    if d is None:
        print('RESULT: FAIL -- docs/PORTABILITY.md is missing; the scan is not '
              'working')
        return 1
    d_x86, d_arm = d
    if not d_x86 and not d_arm:
        print('RESULT: FAIL -- section "%s" lists no CPU rows; the parser is '
              'not working' % SECTION)
        return 1

    fails = []
    for label, doc_list, script_list in (('x86-64', d_x86, s_x86),
                                         ('AArch64', d_arm, s_arm)):
        if doc_list != script_list:
            fails.append('%s: documented %s, script iterates %s'
                         % (label, doc_list, script_list))

    if fails:
        print('=== qemu-model gate: %d problem(s) ===' % len(fails))
        for f in fails:
            print('  FAIL', f)
        return 1
    print('RESULT: PASS -- the documented CPU list matches the %d x86-64 and '
          '%d AArch64 models the script iterates'
          % (len(d_x86), len(d_arm)))
    return 0


if __name__ == '__main__':
    sys.exit(main())

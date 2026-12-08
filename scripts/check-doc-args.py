#!/usr/bin/env python3
# SP251: assert that every documented invocation of a script is ACCEPTED by
# that script's own argument dispatcher.
#
# Method: parse the script's `case "$1" in ... esac` dispatch (the authority on
# what the script accepts), then parse every documented `bash scripts/<name>`
# invocation and check each argument against the dispatcher.  An argument the
# dispatcher rejects (falls through to `*)` with an error) is a documentation
# defect: the reader copies a command that exits non-zero.
#
# Only flags and positional literals are checked; `--flag=value` forms are
# accepted when the dispatcher has a `--flag=*` branch.
import io, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from docgate_common import documented_files  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def strip_comments(txt):
    return re.sub(r'^\s*#.*$', '', txt, flags=re.M)


def documented_invocations():
    """Yield (doc_rel, script_relpath, [args]) for each `bash scripts/x.sh ...`."""
    seen = set()
    for path in documented_files():
        rel = os.path.relpath(path, ROOT)
        txt = strip_comments(io.open(path, encoding='utf-8', errors='replace').read())
        # The argument list stops at the end of the line or at a shell
        # separator.  `\s+` used to cross newlines, so a snippet like
        #
        #     bash scripts/build-wsl.sh release native
        #     bash scripts/check-cxx-matrix.sh
        #
        # handed `bash` and `scripts/check-cxx-matrix.sh` to the first script
        # as if they were its arguments.
        for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)'
                             r'([^\n;|&<>`#]*)', txt):
            script = m.group(1)
            args = m.group(2).split()
            key = (script, tuple(args))
            if key in seen:
                continue
            seen.add(key)
            yield rel, script, args


def dispatcher(script_path):
    """Return (positional_literals, flags, accepts_unknown) from the case stmt."""
    txt = io.open(script_path, encoding='utf-8', errors='replace').read()
    # The dispatcher is the `case "$1" in` inside a `while [ "$#" -gt 0 ]`
    # loop, NOT the first `case "$1" in` in the file: perf-floor-gate.sh has a
    # helper (valid_floor) whose own `case "$1" in` comes first.  Prefer a
    # `case "$1" in` that appears after a `$#`-based loop guard; fall back to
    # the first one.
    starts = [m.start() for m in re.finditer(r'case "\$1" in', txt)]
    if not starts:
        return None
    loop = re.search(r'while\s*\[\s*"\$#"', txt)
    start = starts[0]
    if loop:
        after = [p for p in starts if p > loop.start()]
        if after:
            start = after[0]
    tail = txt[start:]
    # The body ends at the first `esac` at the same indentation as the `case`.
    indent = txt[txt.rfind('\n', 0, start) + 1:start]
    m = re.search(r'^(%s)esac\s*$' % re.escape(indent), tail, re.M)
    if not m:
        return None
    body = tail[:m.start()]
    literals = set()
    flags = set()
    value_flags = set()
    accepts_unknown = False
    saw_branch = False
    lines = body.split('\n')
    for idx, line in enumerate(lines):
        s = line.strip()
        # A branch pattern is at nesting depth 1: it must not start with a
        # keyword.  This rejects the `case "${MODE}" in ...` lines that the
        # body scan used to treat as patterns.  The pattern may be alone on its
        # line (`--build-dir)`), so `\s` after `)` is optional.
        mm = re.match(r'^([^)]+)\)(\s|$)', s)
        if not mm or s.startswith('case '):
            continue
        saw_branch = True
        pat = mm.group(1)
        if pat == '*':
            # `*)` with an error message = rejects; without = accepts anything.
            # The rejection handler may sit on the next line (`*)` alone, then
            # `die_usage ...`), so look at the following lines of this branch.
            blob = s
            for nxt in lines[idx + 1:idx + 4]:
                t = nxt.strip()
                if re.match(r'^[^)]+\)(\s|$)', t) or t == ';;':
                    break
                blob += ' ' + t
            accepts_unknown = ('error:' not in blob and 'usage 1' not in blob
                               and 'die_usage' not in blob
                               and 'usage 2' not in blob
                               and 'exit 2' not in blob and 'exit 1' not in blob)
            continue
        # A flag consumes the next argument when its branch shifts by two, or
        # when a `shift 2` appears on a following line of the same branch.
        takes_value = 'shift 2' in s or 'shift;' in s
        if not takes_value:
            for nxt in lines[idx + 1:idx + 5]:
                t = nxt.strip()
                if re.match(r'^[^)]+\)\s', t) or t == ';;':
                    break
                if 'shift 2' in t:
                    takes_value = True
                    break
        for tok in pat.split('|'):
            tok = tok.strip()
            if tok.startswith('-'):
                flags.add(tok)
                if takes_value:
                    value_flags.add(tok)
            else:
                literals.add(tok)
    if not saw_branch:
        return None
    return {'literals': literals, 'flags': flags,
            'value_flags': value_flags,
            'accepts_unknown': accepts_unknown}


def arg_accepted(arg, disp):
    if arg.startswith('--'):
        name = arg.split('=')[0]
        if name in disp['flags']:
            return True
        # `--flag=value` is accepted when the dispatcher has `--flag=*`
        for f in disp['flags']:
            if f.endswith('*') and name.startswith(f[:-1]):
                return True
        return disp['accepts_unknown']
    if arg.startswith('-') and arg != '-':
        return arg in disp['flags'] or disp['accepts_unknown']
    return arg in disp['literals'] or disp['accepts_unknown']


def main():
    failures = 0
    checked = 0
    for rel, script, args in documented_invocations():
        path = os.path.join(ROOT, script)
        if not os.path.isfile(path):
            continue   # existence is the other gate's job
        disp = dispatcher(path)
        if disp is None:
            print('SKIP %s: no case dispatcher found in %s' % (rel, script))
            continue
        for i, a in enumerate(args):
            # A `--flag VALUE` pair: VALUE is checked by the flag's own branch,
            # not as a positional.  This gate only asserts that the flag name is
            # dispatched; value validation belongs to the script.
            if i > 0 and args[i - 1] in disp['value_flags']:
                continue
            checked += 1
            if not arg_accepted(a, disp):
                print('FAIL %s: %s does not accept argument %r'
                      % (rel, script, a))
                failures += 1
    if failures:
        print('RESULT: FAIL -- %d documented argument(s) rejected by their script'
              % failures)
        return 1
    if checked == 0:
        print('RESULT: FAIL -- zero documented arguments checked; every invocation was skipped')
        return 1
    print('RESULT: PASS -- all %d documented argument(s) accepted' % checked)
    return 0


if __name__ == '__main__':
    sys.exit(main())

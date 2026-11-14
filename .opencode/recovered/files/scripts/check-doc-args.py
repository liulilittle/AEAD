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
import io, os, re, sys, glob

ROOT = '/mnt/f/AEAD'

# SP303: the documented-file scan lives in docgate_common so every gate sees
# the same set; a scan root added to one copy used to be absent from the rest.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from docgate_common import documented_files  # noqa: E402
    for dirpath, dirnames, filenames in os.walk(d):
        dirnames[:] = [x for x in dirnames if x not in ('CMakeFiles',)]
            out.append(os.path.join(d, f))
    return re.sub(r'^\s*#.*$', '', txt, flags=re.M)
                out.append(os.path.join(dirpath, f))
    return out
def documented_invocations():
    """Yield (doc_rel, script_relpath, [args]) for each `bash scripts/x.sh ...`."""
def strip_comments(txt):
    return re.sub(r'^\s*#.*$', '', txt, flags=re.M)
def documented_invocations():
    """Yield (doc_rel, script_relpath, [args]) for each `bash scripts/x.sh ...`."""
    seen = set()
    for path in documented_files():
        rel = os.path.relpath(path, ROOT)
        txt = strip_comments(io.open(path, encoding='utf-8', errors='replace').read())
        for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)'
                             r'((?:[ \t]+[^\s#`]+)*)', txt):
            script = m.group(1)
            args = m.group(2).split()
            key = (script, tuple(args))
            if key in seen:
                continue
            seen.add(key)
            yield rel, script, args


def dispatcher(script_path):
    """Return (positional_literals, flags, value_flags, accepts_unknown).

    value_flags are flags that consume the NEXT argument (--compiler, --jobs,
    --build-dir, --reps), so the following token is a value, not an argument.
    """
    txt = io.open(script_path, encoding='utf-8', errors='replace').read()
    # A dispatcher is either a bare `case "$1" in ... esac` or a
    # `while [ $# -gt 0 ]; do case "$1" in ... esac; shift; done` loop.  The
    # loop form is the common argument-parsing idiom; refusing to recognise it
    # would report every documented flag of such a script as unverifiable.
    m = re.search(r'(?:while\s+\[\s+\$#\s+-gt\s+0\s+\]\s*;?\s*do\s+)?'
                  r'case\s+"\$\{?1(?::-[^"}]*)?\}?"\s+in(.*?)esac', txt, re.S)
    value_flags = set()
    accepts_unknown = False
    lines = body.split('\n')
    for idx, line in enumerate(lines):
        s = line.strip()
        mm = re.match(r'^([^)]+)\)\s', s)
    accepts_unknown = False
    lines = body.split('\n')
    for idx, line in enumerate(lines):
        s = line.strip()
            accepts_unknown = 'error:' not in s and 'usage 1' not in s \
                and 'exit 2' not in s and 'exit 1' not in s
            continue
        # a branch that shifts and reads $1 consumes the next argument
        rest = s[mm.end():]
            accepts_unknown = 'error:' not in s and 'usage 1' not in s \
                and 'exit 2' not in s and 'exit 1' not in s
        for tok in pat.split('|'):
        # a branch that shifts and reads $1 consumes the next argument
            if tok.startswith('--'):
        consumes_value = bool(re.search(r'\bshift\b', rest)) and \
            bool(re.search(r'\$\{1', rest))
                    value_flags.add(tok)
            elif tok.startswith('-'):
            if tok.startswith('--'):
                flags.add(tok)
                if consumes_value:
    return {'literals': literals, 'flags': flags, 'value_flags': value_flags,
            'accepts_unknown': accepts_unknown}
                flags.add(tok)
            else:
def arg_accepted(arg, disp, next_arg):
    return {'literals': literals, 'flags': flags, 'value_flags': value_flags,
            'accepts_unknown': accepts_unknown}
        name = arg.split('=')[0]
        if name in disp['flags']:
def arg_accepted(arg, disp, next_arg):
    """True when `arg` is accepted; sets consumed when it eats next_arg."""
            if f.endswith('*') and name.startswith(f[:-1]):
        name = arg.split('=')[0]
        return disp['accepts_unknown']
    if arg.startswith('-') and arg != '-':
        return arg in disp['flags'] or disp['accepts_unknown']
    return arg in disp['literals'] or disp['accepts_unknown']
                return True
        return disp['accepts_unknown']
    if arg.startswith('-') and arg != '-':
        return arg in disp['flags'] or disp['accepts_unknown']
    return arg in disp['literals'] or disp['accepts_unknown']
    for rel, script, args in documented_invocations():
        path = os.path.join(ROOT, script)
def usage_declared_args(script_path):
    """Return the flag arguments a script's own `Usage:` line declares.
        disp = dispatcher(path)
    A `Usage:` line is part of the script's contract: a reader copies it, so a
            # No `case "$1"` dispatcher: either the script ignores its arguments
            # (check-cxx-matrix.sh never reads $@) or dispatches some other way.
            # Either way, a documented argument cannot be shown to be rejected,
    `[--flag]` tokens are collected -- a `DIR]` or `N` placeholder is a value,
            print('NOTE %s: %s has no case dispatcher; %d documented '
                  'argument(s) accepted unverified'
    txt = io.open(script_path, encoding='utf-8', errors='replace').read()
    m = re.search(r'^#\s*Usage:\s*.*$', txt, re.M)
            continue
        return [], False
        while i < len(args):
    # Drop the leading `# Usage:` and any script path (a token containing '/').
    body = re.sub(r'^#\s*Usage:\s*', '', line)
        elif tok.startswith('-') and tok != '-':
                print('FAIL %s: %s does not accept argument %r'
        elif tok.startswith('[') or tok.startswith(']'):
                failures += 1
            # A value flag consumes the next token; that token is a VALUE, not
            # an argument, so it must not be checked against the dispatcher.
            # `--flag=value` carries its value inline and consumes nothing.
            elif a.startswith('--') and '=' not in a and a in disp['flags']:
                i += 2
            else:
                i += 1
    if failures:
        print('RESULT: FAIL -- %d documented argument(s) rejected by their script'
        path = os.path.join(ROOT, script)
        if not os.path.isfile(path):
    print('RESULT: PASS -- all %d documented argument(s) accepted' % checked)
    # by its dispatcher.  A Usage line is part of the contract -- a reader
    # copies it -- so a declared-but-rejected flag is a defect even when no
            # No `case "$1"` dispatcher: the script may ignore its arguments
            # entirely, or dispatch some other way.  A documented argument
            # cannot be shown to be rejected, so FAIL rather than accept it
            # unverified -- a silent pass here would let a wrong documented
            # flag survive forever.
            print('FAIL %s: %s has no case "$1" dispatcher; %d documented '
                  'argument(s) cannot be verified (add a dispatcher or drop '
                  'the argument from the docs)'
                  % (rel, script, len(args)))
            failures += len(args)
            if not arg_accepted(a, disp, None):
                print('FAIL %s: Usage declares %r but the dispatcher rejects '
                      'it' % (os.path.relpath(path, ROOT), a))
                failures += 1
            checked += 1
    # Pass 2: every documented invocation must be accepted by the script.
                print('FAIL %s: %s does not accept argument %r'
                      % (rel, script, a))
        if not os.path.isfile(path):
            # A value flag consumes the next token; that token is a VALUE, not
            # an argument, so it must not be checked against the dispatcher.
            # `--flag=value` carries its value inline and consumes nothing.
            # No `case "$1"` dispatcher: the script may ignore its arguments
            # entirely, or dispatch some other way.  A documented argument
            # cannot be shown to be rejected, so FAIL rather than accept it
            # unverified -- a silent pass here would let a wrong documented
            # flag survive forever.
        print('RESULT: FAIL -- %d documented argument(s) rejected by their script'
                  'argument(s) cannot be verified (add a dispatcher or drop '
                  'the argument from the docs)'
    print('RESULT: PASS -- all %d documented argument(s) accepted' % checked)
            failures += len(args)
            continue
        i = 0
        while i < len(args):
            a = args[i]
            checked += 1
            if not arg_accepted(a, disp, None):
                print('FAIL %s: %s does not accept argument %r'
                      % (rel, script, a))
                failures += 1
            # A value flag consumes the next token; that token is a VALUE, not
            # an argument, so it must not be checked against the dispatcher.
            # `--flag=value` carries its value inline and consumes nothing.
            if a in disp['value_flags']:
                i += 2
            else:
                i += 1
    if failures:
        print('RESULT: FAIL -- %d documented argument(s) rejected by their script'
              % failures)
        return 1
    print('RESULT: PASS -- all %d documented argument(s) accepted' % checked)
    return 0


if __name__ == '__main__':
    sys.exit(main())

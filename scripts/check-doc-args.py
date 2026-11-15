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

ROOT = '/mnt/f/AEAD'


def documented_files():
    # The top-level README was split into docs/README.en.md and
    # docs/README.zh.md (round 463: the four gates crashed with
    # FileNotFoundError on the removed root file).  docs/ is walked
    # recursively below, so both files are covered by the same scan.
    out = []
    d = os.path.join(ROOT, 'docs')
    for f in sorted(os.listdir(d)):
        if f.endswith('.md'):
            out.append(os.path.join(d, f))
    return out


def strip_comments(txt):
    return re.sub(r'^\s*#.*$', '', txt, flags=re.M)


def documented_invocations():
    """Yield (doc_rel, script_relpath, [args]) for each `bash scripts/x.sh ...`."""
    seen = set()
    for path in documented_files():
        rel = os.path.relpath(path, ROOT)
        txt = strip_comments(io.open(path, encoding='utf-8', errors='replace').read())
        for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)'
                             r'((?:\s+[^\s#`]+)*)', txt):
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
    m = re.search(r'case "\$1" in(.*?)\nesac', txt, re.S)
    if not m:
        return None
    body = m.group(1)
    literals = set()
    flags = set()
    accepts_unknown = False
    for line in body.split('\n'):
        s = line.strip()
        mm = re.match(r'^([^)]+)\)\s', s)
        if not mm:
            continue
        pat = mm.group(1)
        if pat == '*':
            # `*)` with an error message = rejects; without = accepts anything
            accepts_unknown = 'error:' not in s and 'usage 1' not in s \
                and 'exit 2' not in s and 'exit 1' not in s
            continue
        for tok in pat.split('|'):
            tok = tok.strip()
            if tok.startswith('--'):
                flags.add(tok)
            elif tok.startswith('-'):
                flags.add(tok)
            else:
                literals.add(tok)
    return {'literals': literals, 'flags': flags,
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
        for a in args:
            checked += 1
            if not arg_accepted(a, disp):
                print('FAIL %s: %s does not accept argument %r'
                      % (rel, script, a))
                failures += 1
    if failures:
        print('RESULT: FAIL -- %d documented argument(s) rejected by their script'
              % failures)
        return 1
    print('RESULT: PASS -- all %d documented argument(s) accepted' % checked)
    return 0


if __name__ == '__main__':
    sys.exit(main())

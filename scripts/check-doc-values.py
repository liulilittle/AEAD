#!/usr/bin/env python3
# SP252: assert that every documented value-flag VALUE is valid for its flag.
#
# A value flag (--compiler X, --jobs N, --reps N, --mode X) is only half
# checked by the argument gate: that gate verifies the FLAG is accepted, not
# that the VALUE is.  This gate parses each script's value validation:
#   - a second `case "$VAR" in ... esac` enumerating the legal values
#   - a numeric guard (`[ "$VAR" -eq ... ]`, `^[0-9]+$`)
# and checks every documented value against it.
#
# A documented value that the script itself would reject is a documentation
# defect: the reader copies a command that exits non-zero.
import io, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from docgate_common import documented_files  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def strip_comments(txt):
    return re.sub(r'^\s*#.*$', '', txt, flags=re.M)


def documented_invocations():
    seen = set()
    for path in documented_files():
        rel = os.path.relpath(path, ROOT)
        txt = strip_comments(io.open(path, encoding='utf-8', errors='replace').read())
        for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)'
                             r'((?:[ \t]+[^\s#`]+)*)', txt):
            key = (m.group(1), m.group(2))
            if key in seen:
                continue
            seen.add(key)
            yield rel, m.group(1), m.group(2).split()


def value_validations(script_path):
    """Map flag -> validator for flags that take a value.

    A validator is ('enum', {values}) or ('positive_int',) or None.
    """
    txt = io.open(script_path, encoding='utf-8', errors='replace').read()
    # Which flags consume a value (same rule as the arg gate).
    m = re.search(r'case\s+"\$1"\s+in(.*?)esac', txt, re.S)
    if not m:
        return {}
    body = m.group(1)
    flag_to_var = {}
    for line in body.split('\n'):
        s = line.strip()
        mm = re.match(r'^([^)]+)\)\s', s)
        if not mm:
            continue
        pat = mm.group(1)
        rest = s[mm.end():]
        consumes = bool(re.search(r'\bshift\b', rest)) and bool(re.search(r'\$\{1', rest))
        if not consumes:
            continue
        vm = re.search(r'(\w+)="\$\{1', rest)
        if not vm:
            continue
        var = vm.group(1)
        for tok in pat.split('|'):
            tok = tok.strip()
            if tok.startswith('--'):
                flag_to_var[tok] = var

    validators = {}
    for flag, var in flag_to_var.items():
        # a second case statement switching on $VAR
        cm = re.search(r'case\s+"\$\{?%s\}?"\s+in(.*?)esac' % re.escape(var), txt, re.S)
        if cm:
            vals = set()
            for line in cm.group(1).split('\n'):
                s = line.strip()
                vm = re.match(r'^([^)]+)\)', s)
                if not vm:
                    continue
                for tok in vm.group(1).split('|'):
                    tok = tok.strip()
                    if tok and tok != '*' and not tok.startswith('*'):
                        vals.add(tok)
            if vals:
                validators[flag] = ('enum', vals)
                continue
        # a numeric guard.  Every alternative must stay attached to the
        # variable: an unparenthesised `|` made each of -le/-ge/-gt/-lt match
        # anywhere in the file, so any flag whose value happened to be a path
        # was validated as a positive integer.
        m = re.escape(var)
        if re.search(r'\$\{?%s\}?[^\n]*(?:-eq|-le|-ge|-gt|-lt)' % m, txt) or \
           re.search(r'[ "\']?\$\{?%s\}?[ "\']?\s*!~\s*\^\[0-9\]' % m, txt) or \
           re.search(r'\$\{?%s\}?\s*!~\s*\^\[0-9\]' % m, txt):
            validators[flag] = ('positive_int',)
            continue
        validators[flag] = None
    return validators


def value_ok(value, validator):
    if validator is None:
        return True
    kind = validator[0]
    if kind == 'enum':
        return value in validator[1]
    if kind == 'positive_int':
        return value.isdigit() and int(value) > 0
    return True


def main():
    failures = 0
    checked = 0
    for rel, script, args in documented_invocations():
        path = os.path.join(ROOT, script)
        if not os.path.isfile(path):
            continue
        validators = value_validations(path)
        i = 0
        while i < len(args):
            a = args[i]
            if a.startswith('--') and a in validators:
                v = None
                if '=' in a:
                    v = a.split('=', 1)[1]
                elif i + 1 < len(args):
                    v = args[i + 1]
                if v is not None:
                    checked += 1
                    if not value_ok(v, validators[a]):
                        print('FAIL %s: %s %s=%r is not a legal value (%s)'
                              % (rel, script, a, v,
                                 sorted(validators[a][1]) if validators[a] and validators[a][0] == 'enum'
                                 else 'positive integer'))
                        failures += 1
                i += 2 if '=' not in a else 1
                continue
            i += 1
    if failures:
        print('RESULT: FAIL -- %d documented value(s) rejected by their script'
              % failures)
        return 1
    if checked == 0:
        print('RESULT: FAIL -- zero documented values checked; every invocation was skipped')
        return 1
    print('RESULT: PASS -- all %d documented value(s) legal' % checked)
    return 0


if __name__ == '__main__':
    sys.exit(main())

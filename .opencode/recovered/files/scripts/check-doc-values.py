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

ROOT = '/mnt/f/AEAD'


def documented_files():
    out = [os.path.join(ROOT, 'README.md')]
    d = os.path.join(ROOT, 'docs')
    for f in sorted(os.listdir(d)):
        if f.endswith('.md'):
            out.append(os.path.join(d, f))
    return out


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
            seen.add(key)
    A validator is ('enum', {values}) or ('positive_int',) or None.
    """
    txt = io.open(script_path, encoding='utf-8', errors='replace').read()
    # Which flags consume a value (same rule as the arg gate).  Accept both
    # the bare `case "$1" in` form and the `while [ $# -gt 0 ]; do case ...`
    # loop form, and both `"$1"` and `"${1:-}"`.
    m = re.search(r'(?:while\s+\[\s+\$#\s+-gt\s+0\s+\]\s*;?\s*do\s+)?'
                  r'case\s+"\$\{?1(?::-[^"}]*)?\}?"\s+in(.*?)esac', txt, re.S)
    txt = io.open(script_path, encoding='utf-8', errors='replace').read()
    # Which flags consume a value (same rule as the arg gate).  Accept both
    # the bare `case "$1" in` form and the `while [ $# -gt 0 ]; do case ...`
    # loop form, and both `"$1"` and `"${1:-}"`.
    m = re.search(r'(?:while\s+\[\s+\$#\s+-gt\s+0\s+\]\s*;?\s*do\s+)?'
                  r'case\s+"\$\{?1(?::-[^"}]*)?\}?"\s+in(.*?)esac', txt, re.S)
        mm = re.match(r'^([^)]+)\)\s', s)
        rest = s[mm.end():]
        consumes = bool(re.search(r'\bshift\b', rest)) and bool(re.search(r'\$\{1', rest))
        pat = mm.group(1)
    for line in body.split('\n'):
        consumes = bool(re.search(r'\bshift\b', rest)) and bool(re.search(r'\$\{1', rest))
        mm = re.match(r'^([^)]+)\)\s', s)
            continue
        vm = re.search(r'(\w+)="\$\{1', rest)
        for tok in pat.split('|'):
            tok = tok.strip()
        consumes = bool(re.search(r'\bshift\b', rest)) and bool(re.search(r'\$\{1', rest))
                flag_to_var[tok] = var
            tok = tok.strip()
        vm = re.search(r'(\w+)="\$\{1', rest)
    for flag, var in flag_to_var.items():
        # a second case statement switching on $VAR
        cm = re.search(r'case\s+"\$\{?%s\}?"\s+in(.*?)esac' % re.escape(var), txt, re.S)
    for flag, var in flag_to_var.items():
        # a second case statement switching on $VAR
        cm = re.search(r'case\s+"\$\{?%s\}?"\s+in(.*?)esac' % re.escape(var), txt, re.S)
                flag_to_var[tok] = var
                vm = re.match(r'^([^)]+)\)', s)
            for line in cm.group(1).split('\n'):
    for flag, var in flag_to_var.items():
        # a second case statement switching on $VAR
        cm = re.search(r'case\s+"\$\{?%s\}?"\s+in(.*?)esac' % re.escape(var), txt, re.S)
                    if tok and tok != '*' and not tok.startswith('*'):
                for tok in vm.group(1).split('|'):
            for line in cm.group(1).split('\n'):
                    if tok and tok != '*' and not tok.startswith('*'):
                vm = re.match(r'^([^)]+)\)', s)
                if not vm:
        if re.search(r'\$\{?%s\}?[^\n]*\-eq|\-le|\-ge|\-gt|\-lt' % re.escape(var), txt) or \
           re.search(r'[ "\']?\$\{?%s\}?[ "\']?\s*!~\s*\^[0-9]' % re.escape(var), txt) or \
           re.search(r'\$\{?%s\}?[^n]*\[0-9\]\+' % re.escape(var), txt):
        if re.search(r'\$\{?%s\}?[^\n]*\-eq|\-le|\-ge|\-gt|\-lt' % re.escape(var), txt) or \
           re.search(r'[ "\']?\$\{?%s\}?[ "\']?\s*!~\s*\^[0-9]' % re.escape(var), txt) or \
           re.search(r'\$\{?%s\}?[^n]*\[0-9\]\+' % re.escape(var), txt):
                validators[flag] = ('enum', vals)
                continue
        validators[flag] = None
        if re.search(r'\$\{?%s\}?[^\n]*\-eq|\-le|\-ge|\-gt|\-lt' % re.escape(var), txt) or \
           re.search(r'[ "\']?\$\{?%s\}?[ "\']?\s*!~\s*\^[0-9]' % re.escape(var), txt) or \
           re.search(r'\$\{?%s\}?[^n]*\[0-9\]\+' % re.escape(var), txt):
            validators[flag] = ('positive_int',)
    if validator is None:
        return value in validator[1]
    if kind == 'positive_int':
        return value.isdigit() and int(value) > 0
        return value in validator[1]
def value_ok(value, validator):
        return value.isdigit() and int(value) > 0
        return True
    kind = validator[0]
    if kind == 'enum':
    for rel, script, args in documented_invocations():
        path = os.path.join(ROOT, script)
        return value.isdigit() and int(value) > 0
    for rel, script, args in documented_invocations():
        validators = value_validations(path)
        if not os.path.isfile(path):
        while i < len(args):
        validators = value_validations(path)
            # `--flag value` and `--flag=value` name the same flag; strip the
            # The script has no recognisable dispatcher, so no value can be
            # verified.  FAIL rather than silently pass -- a value check that
            # `--flag value` and `--flag=value` name the same flag; strip the
            bad = [a for a in args if a.startswith('--')]
            print('FAIL %s: %s has no case "$1" dispatcher; %d documented '
        if not validators and any(a.startswith('--') for a in args):
            # The script has no recognisable dispatcher, so no value can be
            # verified.  FAIL rather than silently pass -- a value check that
            # never runs is not a check.
            bad = [a for a in args if a.startswith('--')]
            print('FAIL %s: %s has no case "$1" dispatcher; %d documented '
                        print('FAIL %s: %s %s=%r is not a legal value (%s)'
            # `--flag value` and `--flag=value` name the same flag; strip the
                                 sorted(validators[flag][1]) if validators[flag] and validators[flag][0] == 'enum'
            flag = a.split('=', 1)[0] if a.startswith('--') else a
            if flag.startswith('--') and flag in validators:
                i += 2 if '=' not in a else 1
                if '=' in a:
            # `--flag value` and `--flag=value` name the same flag; strip the
            # inline value before looking the flag up.
        print('RESULT: FAIL -- %d documented value(s) rejected by their script'
            if flag.startswith('--') and flag in validators:
                    checked += 1
    print('RESULT: PASS -- all %d documented value(s) legal' % checked)
                        print('FAIL %s: %s %s=%r is not a legal value (%s)'
                              % (rel, script, flag, v,
                                 sorted(validators[flag][1]) if validators[flag] and validators[flag][0] == 'enum'
                                 else 'positive integer'))
                        failures += 1
                i += 2 if '=' not in a else 1
                continue
            i += 1
    if failures:
        print('RESULT: FAIL -- %d documented value(s) rejected by their script'
              % failures)
        return 1
    print('RESULT: PASS -- all %d documented value(s) legal' % checked)
    return 0


if __name__ == '__main__':
    sys.exit(main())

#!/usr/bin/env python3
# SP250: verify that every build/test command documented in README.md and
# docs/*.md refers to something real:
#   - `bash scripts/<name>.sh`  -> the script must exist
#   - `--test-dir <dir>`        -> the directory must exist
#   - `--target <name>`         -> the target must exist in a configured tree
# Commands inside comments are ignored (a commented-out command is not a
# documented instruction).
import io, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from docgate_common import documented_files  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def strip_comments(txt):
    # Remove whole-line comments; keep inline text (a command may follow #).
    return re.sub(r'^\s*#.*$', '', txt, flags=re.M)


# Reports quote this gate's own output inside fenced blocks
# ("FAIL README.md: --target bench_digest not checked: ...").  Those lines are
# evidence, not commands the reader is told to run.
GATE_OUTPUT = re.compile(r'^\s*(FAIL|PASS|RESULT|SKIP|ok)\b')


def strip_gate_output(txt):
    return '\n'.join(l for l in txt.split('\n') if not GATE_OUTPUT.match(l))


def known_targets():
    """Target names from a configured build tree (build.ninja outputs).

    Returns (names, configured).  An empty name set with configured=True is a
    real tree that defines no targets; configured=False means the tree is not
    there, which must FAIL rather than silently skip the --target check.
    """
    ninja = os.path.join(ROOT, 'build/wsl-release-native/build.ninja')
    known = set()
    if not os.path.isfile(ninja):
        return known, False
    txt = io.open(ninja, encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'^build\s+([^\s:]+):', txt, re.M):
        known.add(os.path.basename(m.group(1)))
    return known, True


# Documentation prose writes placeholders such as `--test-dir <dir>` and
# `--target <name>`; those describe the flag's grammar, not a real command.
PLACEHOLDER = re.compile(r'^[<\[].*[>\]]$|^\.\.\.$|^<.*>$')


def is_placeholder(tok):
    return bool(PLACEHOLDER.match(tok)) or tok in ('...', '<dir>', '<name>')


def main():
    failures = 0
    seen = set()
    targets, tree_configured = known_targets()

    for path in documented_files():
        rel = os.path.relpath(path, ROOT)
        txt = strip_comments(io.open(path, encoding='utf-8', errors='replace').read())
        txt = strip_gate_output(txt)

        for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)', txt):
            key = ('script', m.group(1))
            if key in seen:
                continue
            seen.add(key)
            if not os.path.isfile(os.path.join(ROOT, m.group(1))):
                print('FAIL %s: script %s does not exist' % (rel, m.group(1)))
                failures += 1

        for m in re.finditer(r'--test-dir\s+([^\s`]+)', txt):
            tok = m.group(1).rstrip('.,;:')
            if is_placeholder(tok):
                continue
            key = ('testdir', tok)
            if key in seen:
                continue
            seen.add(key)
            if not os.path.isdir(os.path.join(ROOT, tok)):
                print('FAIL %s: --test-dir %s does not exist' % (rel, tok))
                failures += 1

        for m in re.finditer(r'--target\s+([A-Za-z0-9_.-]+(?:\s+[A-Za-z0-9_.-]+)*)', txt):
            for tg in m.group(1).split():
                # SP250: the multi-word capture runs past the end of the
                # command line and swallows a following line that is just
                # "." (e.g. a `cd` continuation).  "." is not a target.
                if tg == '.' or is_placeholder(tg):
                    continue
                key = ('target', tg)
                if key in seen:
                    continue
                seen.add(key)
                if not tree_configured:
                    print('FAIL %s: --target %s not checked: build tree '
                          'build/wsl-release-native is not configured'
                          % (rel, tg))
                    failures += 1
                elif tg not in targets:
                    print('FAIL %s: --target %s not in the configured tree'
                          % (rel, tg))
                    failures += 1

    if failures:
        print('RESULT: FAIL -- %d documented command(s) refer to nothing real' % failures)
        return 1
    # Nothing matched means the documentation or the three patterns changed;
    # either way no command was verified.  build-all's run_stage reads only the
    # exit status, so a silent PASS here is recorded as a passing stage.
    if not seen:
        print('RESULT: FAIL -- no documented command was found at all; the scan '
              'is not working (%d doc file(s) read)' % len(documented_files()))
        return 1
    print('RESULT: PASS -- every documented script/test-dir/target exists '
          '(%d reference(s) checked)' % len(seen))
    return 0


if __name__ == '__main__':
    sys.exit(main())

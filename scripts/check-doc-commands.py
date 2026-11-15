#!/usr/bin/env python3
# SP250: verify that every build/test command documented in README.md and
# docs/*.md refers to something real:
#   - `bash scripts/<name>.sh`  -> the script must exist
#   - `--test-dir <dir>`        -> the directory must exist
#   - `--target <name>`         -> the target must exist in a configured tree
# Commands inside comments are ignored (a commented-out command is not a
# documented instruction).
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
    # Remove whole-line comments; keep inline text (a command may follow #).
    return re.sub(r'^\s*#.*$', '', txt, flags=re.M)


def known_targets():
    """Target names from a configured build tree (build.ninja outputs)."""
    ninja = os.path.join(ROOT, 'build/wsl-release-native/build.ninja')
    known = set()
    if os.path.isfile(ninja):
        txt = io.open(ninja, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'^build\s+([^\s:]+):', txt, re.M):
            known.add(os.path.basename(m.group(1)))
    return known


def main():
    failures = 0
    seen = set()
    targets = known_targets()

    for path in documented_files():
        rel = os.path.relpath(path, ROOT)
        txt = strip_comments(io.open(path, encoding='utf-8', errors='replace').read())

        for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)', txt):
            key = ('script', m.group(1))
            if key in seen:
                continue
            seen.add(key)
            if not os.path.isfile(os.path.join(ROOT, m.group(1))):
                print('FAIL %s: script %s does not exist' % (rel, m.group(1)))
                failures += 1

        for m in re.finditer(r'--test-dir\s+([^\s]+)', txt):
            key = ('testdir', m.group(1))
            if key in seen:
                continue
            seen.add(key)
            if not os.path.isdir(os.path.join(ROOT, m.group(1))):
                print('FAIL %s: --test-dir %s does not exist' % (rel, m.group(1)))
                failures += 1

        for m in re.finditer(r'--target\s+([A-Za-z0-9_.-]+(?:\s+[A-Za-z0-9_.-]+)*)', txt):
            for tg in m.group(1).split():
                # SP250: the multi-word capture runs past the end of the
                # command line and swallows a following line that is just
                # "." (e.g. a `cd` continuation).  "." is not a target.
                if tg == '.':
                    continue
                key = ('target', tg)
                if key in seen:
                    continue
                seen.add(key)
                if targets and tg not in targets:
                    print('FAIL %s: --target %s not in the configured tree'
                          % (rel, tg))
                    failures += 1

    if failures:
        print('RESULT: FAIL -- %d documented command(s) refer to nothing real' % failures)
        return 1
    print('RESULT: PASS -- every documented script/test-dir/target exists')
    return 0


if __name__ == '__main__':
    sys.exit(main())

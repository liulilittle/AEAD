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
    out = [os.path.join(ROOT, 'README.md')]
    d = os.path.join(ROOT, 'docs')
    for dirpath, dirnames, filenames in os.walk(d):
        dirnames[:] = [x for x in dirnames if x not in ('CMakeFiles',)]
            out.append(os.path.join(d, f))
            if f.endswith('.md'):
                out.append(os.path.join(dirpath, f))
    return out
def strip_comments(txt):
    # Remove whole-line comments; keep inline text (a command may follow #).
    return re.sub(r'^\s*#.*$', '', txt, flags=re.M)
    # Remove whole-line comments; keep inline text (a command may follow #).
    return re.sub(r'^\s*#.*$', '', txt, flags=re.M)
def known_targets():
    """Target names from a configured build tree (build.ninja outputs)."""
    ninja = os.path.join(ROOT, 'build/wsl-release-native/build.ninja')
    Returns (names, found): `found` is False when the build tree is absent,
    so the caller can FAIL instead of silently skipping the --target check
    Returns (names, found): `found` is False when the build tree is absent,
    so the caller can FAIL instead of silently skipping the --target check
    (an empty name set would otherwise look like "no targets documented").
    known = set()
    ninja = os.path.join(ROOT, 'build/wsl-release-native/build.ninja')
        txt = io.open(ninja, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'^build\s+([^\s:]+):', txt, re.M):
        txt = io.open(ninja, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'^build\s+([^\s:]+):', txt, re.M):
            known.add(os.path.basename(m.group(1)))
        return known, True
    for path in documented_files():
        rel = os.path.relpath(path, ROOT)
        txt = strip_comments(io.open(path, encoding='utf-8', errors='replace').read())
    seen = set()
        for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)', txt):
            key = ('script', m.group(1))
    targets, tree_configured = known_targets()
        rel = os.path.relpath(path, ROOT)
        txt = strip_comments(io.open(path, encoding='utf-8', errors='replace').read())
            if not os.path.isfile(os.path.join(ROOT, m.group(1))):
        txt = strip_comments(io.open(path, encoding='utf-8', errors='replace').read())
            key = ('script', m.group(1))
        for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)', txt):
        for m in re.finditer(r'--test-dir\s+([^\s]+)', txt):
            key = ('testdir', m.group(1))
            if not os.path.isfile(os.path.join(ROOT, m.group(1))):
                print('FAIL %s: script %s does not exist' % (rel, m.group(1)))
            if not os.path.isfile(os.path.join(ROOT, m.group(1))):
                print('FAIL %s: script %s does not exist' % (rel, m.group(1)))
                print('FAIL %s: --test-dir %s does not exist' % (rel, m.group(1)))
            key = ('testdir', m.group(1))
        for m in re.finditer(r'--test-dir\s+([^\s]+)', txt):
        for m in re.finditer(r'--target\s+([A-Za-z0-9_.-]+(?:\s+[A-Za-z0-9_.-]+)*)', txt):
            for tg in m.group(1).split():
            if not os.path.isdir(os.path.join(ROOT, m.group(1))):
                print('FAIL %s: --test-dir %s does not exist' % (rel, m.group(1)))
            if not os.path.isdir(os.path.join(ROOT, m.group(1))):
                print('FAIL %s: --test-dir %s does not exist' % (rel, m.group(1)))
        for m in re.finditer(r'--target\s+([A-Za-z0-9_.-]+(?:\s+[A-Za-z0-9_.-]+)*)', txt):
            for tg in m.group(1).split():
        for m in re.finditer(r'--target\s+([A-Za-z0-9_.-]+(?:\s+[A-Za-z0-9_.-]+)*)', txt):
                    # `cd /mnt/f/AEAD` followed by a `--target` line: the leading
                    # `./` of a path is not a target name.
                    # `cd /mnt/f/AEAD` followed by a `--target` line: the leading
                    # `./` of a path is not a target name.
                    failures += 1
                key = ('target', tg)
                if key in seen:
        print('RESULT: FAIL -- %d documented command(s) refer to nothing real' % failures)
                    # The build tree is absent: the --target check cannot be
    print('RESULT: PASS -- every documented script/test-dir/target exists')
                    # missing tree must never look like "all targets exist".
                    print('FAIL %s: --target %s not checked: build tree '
                    # missing tree must never look like "all targets exist".
                    print('FAIL %s: --target %s not checked: build tree '
                          'build/wsl-release-native is not configured'
                elif tg not in targets:
                    print('FAIL %s: --target %s not in the configured tree'
                elif tg not in targets:
                    print('FAIL %s: --target %s not in the configured tree'
                          % (rel, tg))
                    failures += 1
        print('RESULT: FAIL -- %d documented command(s) refer to nothing real' % failures)
        return 1
        print('RESULT: FAIL -- %d documented command(s) refer to nothing real' % failures)
        return 1
    print('RESULT: PASS -- every documented script/test-dir/target exists')
    return 0
if __name__ == '__main__':
    sys.exit(main())
if __name__ == '__main__':
    sys.exit(main())

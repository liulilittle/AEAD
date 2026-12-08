#!/usr/bin/env python3
# SP259: report public macros that are defined but used nowhere outside their
# own header.
#
# This is deliberately a REPORT, not a failure: an unused public macro may be
# intentional API surface (a caller could use it tomorrow), so removing it on
# this evidence alone would be wrong.  What the report buys is that the next
# person to touch the API sees the dead weight.
#
# Exclusions:
#   - header guards (`..._H`, `AEAD_H_INCLUDED`) -- never meant to be used;
#   - macros whose name appears in docs/ -- documenting it IS a use.
import io, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INC = os.path.join(ROOT, 'include/aead')

SOURCE_DIRS = ['src', 'tests', 'bench']

# Only tracked content counts as a use.  docs/ on the author's disk holds 258
# internal .md files a clean clone lacks; letting them satisfy "this macro is
# used" would make the verdict depend on local state.  Round 796 measured all
# gates that read docs/ and found this one and check-doc-orphans contaminated.
def tracked_paths():
    try:
        out = subprocess.run(['git', '-C', ROOT, 'ls-files'],
                             capture_output=True, text=True).stdout
    except OSError:
        return None
    return {line.strip() for line in out.splitlines() if line.strip()}


TRACKED = tracked_paths()


def macro_defs():
    defs = {}
    if not os.path.isdir(INC):
        return defs
    for f in sorted(os.listdir(INC)):
        if not f.endswith('.h'):
            continue
        txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
        txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
        for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]*)', txt):
            name = m.group(1)
            if name.endswith('_H') or name.endswith('_INCLUDED'):
                continue
            defs.setdefault(name, []).append((f, m.group(2).strip()))
    return defs


def all_text():
    """Yield (relpath, text) for every tracked source and doc file."""
    for base in SOURCE_DIRS + ['docs', 'scripts']:
        for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
            dirnames[:] = [d for d in dirnames
                           if d not in ('CMakeFiles', '.git', 'backups')]
            for fn in filenames:
                if not fn.endswith(('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
                    continue
                p = os.path.join(dirpath, fn)
                rel = os.path.relpath(p, ROOT).replace('\\', '/')
                if TRACKED is not None and rel not in TRACKED:
                    continue
                try:
                    yield rel, io.open(p, encoding='utf-8',
                                       errors='replace').read()
                except Exception:
                    continue


def main():
    defs = macro_defs()
    texts = list(all_text())

    # A missing or empty source root shrinks the corpus silently: every macro
    # then looks "unused" or "used" depending on what survived, and the report
    # still prints happily.  os.path.isdir alone also accepts an empty
    # directory, which is what a truncated checkout leaves behind (measured:
    # src/ present but empty gave rc=0 PASS).  bench/ is an optional tree that
    # is empty in this repository, so only the required roots are checked;
    # include/ is not walked by all_text() at all (macro_defs() uses HDR).
    covered = {t[0].split(os.sep)[0] for t in texts}
    required = ['src', 'tests', 'docs', 'scripts']
    empty = [b for b in required if b not in covered]
    if empty or not texts or not defs:
        print('RESULT: FAIL -- required corpus root(s) contributed no files: '
              '%s (%d files scanned, %d macros)'
              % (','.join(empty) or 'none', len(texts), len(defs)))
        return 1

    unused = []
    for name, where in sorted(defs.items()):
        hdr = where[0][0]
        used = False
        for rel, txt in texts:
            if os.path.basename(rel) == hdr:
                continue
            if re.search(r'\b%s\b' % re.escape(name), txt):
                used = True
                break
        if not used:
            unused.append((name, hdr, where[0][1]))

    if not macro_defs():
        print('RESULT: FAIL -- zero public macros scanned; the macro scan is not working')
        return 1
    print('=== public macros used nowhere outside their own header: %d ==='
          % len(unused))
    for name, hdr, val in unused:
        print('  %-34s %-22s %s' % (name, hdr, val[:44]))
    print()
    print('NOTE: this is a report, not a failure. An unused public macro may be')
    print('intentional API surface; remove it only with a reason.')
    print('RESULT: PASS -- %d macro(s) scanned, %d unused (report only)'
          % (len(defs), len(unused)))
    return 0


if __name__ == '__main__':
    sys.exit(main())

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
import io, os, re, sys

ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

SOURCE_DIRS = ['src', 'tests', 'bench']


def macro_defs():
    defs = {}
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
    """Yield (relpath, text) for every source and doc file."""
    for base in SOURCE_DIRS + ['docs', 'scripts']:
        for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
            dirnames[:] = [d for d in dirnames
                           if d not in ('CMakeFiles', '.git', 'backups')]
            for fn in filenames:
                if not fn.endswith(('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
                    continue
                p = os.path.join(dirpath, fn)
                try:
                    yield os.path.relpath(p, ROOT), io.open(p, encoding='utf-8',
                                                            errors='replace').read()
                except Exception:
                    continue


def main():
    defs = macro_defs()
    texts = list(all_text())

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

    print('=== public macros used nowhere outside their own header: %d ==='
          % len(unused))
    for name, hdr, val in unused:
        print('  %-34s %-22s %s' % (name, hdr, val[:44]))
    print()
    print('NOTE: this is a report, not a failure. An unused public macro may be')
    print('intentional API surface; remove it only with a reason.')
    return 0


if __name__ == '__main__':
    sys.exit(main())

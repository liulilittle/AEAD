#!/usr/bin/env python3
# SP4 comment-symbol gate: a comment that names an `aead_*` symbol must name a
# symbol the tree actually declares or defines.
#
# Why this gate exists
# --------------------
# src/aead/aead_ccp.c's header comment described the Poly1305 bulk path as
# "(aead_poly1305_blocks_*) when the latched backend provides one".  No such
# symbol has ever existed in this tree: the real entry point is
# aead_poly1305_absorb_ifma, and it is not reachable through
# aead_backend_ops at all.  A reader following that comment would look for a
# functionset that is not there -- the comment was load-bearing fiction, and
# nothing checked it.
#
# The check is deliberately narrow: only identifiers that look like project
# symbols (`aead_` prefix) and only those followed by `(` or `_*` in a comment
# are resolved.  Prose mentions of concepts are not symbols and are not
# checked, so this does not devolve into a spell-checker.
#
# Usage:
#   scripts/check-comment-symbols.py [--src DIR] [--verbose]
#
# Exit status: 0 when every comment symbol resolves, 1 otherwise.
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Files are checked under these roots; the symbol universe is the union of all
# of them, so a comment in src/ may name a test-only helper and vice versa.
COMMENT_ROOTS = ('src', 'include')
SYMBOL_ROOTS = ('src', 'include', 'tests', 'bench')

# WHAT THIS GATE CAN AND CANNOT SEE
# ---------------------------------
# Only two comment shapes are resolved:
#
#   name(          a call-form reference -- `aead_bn_sub_n()` in a docs list
#   name_*         a family wildcard   -- `(aead_poly1305_blocks_*)`
#
# Both shapes are what the two real defects found in this tree looked like.
# A *bare* `aead_...` word is NOT checked: in this codebase bare names are
# overwhelmingly filenames (`aead_soft_internal`, `aead_mac_api`), type names
# (`aead_aead_ctx`) or product names (`aead_aegis`, `aead_xaes`), and resolving
# them produced 18 false positives out of 209 identifiers -- a gate that noisy
# gets switched off, which protects nothing.  The boundary is deliberate.
SYM_RE = re.compile(r'\baead_[A-Za-z0-9_]*(?=\s*\()|\baead_[A-Za-z0-9_]*_\*')

# A family wildcard whose stem ends like a filename refers to files, not to a
# symbol family.
FILENAME_SUFFIXES = (
    '.c', '.h', '.cc', '.cpp', '.py', '.sh', '.md', '.txt',
)

# Extensions that hold code whose identifiers can satisfy a comment.
CODE_EXT = ('.c', '.h', '.cc', '.cpp', '.py', '.sh')

EXEMPT_FILES = {
    # This file's own doc comment quotes the removed fiction as history; it
    # must not make the removed name "exist" again.
}

# A comment that marks the named symbol as *not present* is describing history
# or a proposal, not claiming the symbol exists.  These markers are matched
# case-insensitively against the whole comment block that contains the name.
NON_CLAIM_MARKERS = (
    'not applied here',
    'reported, not applied',
    'intended wiring',
    'had grown',
    'used __atomic_',
    'proposal',
    'proposed',
    'would be',
    'was never',
    'no longer',
    'removed',
    'formerly',
    'previously',
    'historically',
)

FAILURES = []
CHECKED = 0


def code_files(roots):
    for r in roots:
        base = os.path.join(ROOT, r)
        for dirpath, _dirs, names in os.walk(base):
            for n in names:
                if n.endswith(CODE_EXT):
                    yield os.path.join(dirpath, n)


def strip_c_comments(text):
    """Yield (comment_text, is_comment) style blocks: only comments."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == '/' and i + 1 < n and text[i + 1] == '/':
            j = text.find('\n', i)
            if j < 0:
                j = n
            out.append(text[i:j])
            i = j
        elif c == '/' and i + 1 < n and text[i + 1] == '*':
            j = text.find('*/', i + 2)
            if j < 0:
                j = n
            else:
                j += 2
            out.append(text[i:j])
            i = j
        elif c == '"':
            # Skip string literals so quoted code in a log message is not
            # mistaken for a comment.
            j = i + 1
            while j < n:
                if text[j] == '\\':
                    j += 2
                    continue
                if text[j] == '"':
                    j += 1
                    break
                j += 1
            i = j
        else:
            i += 1
    return out


def python_comments(text):
    out = []
    for line in text.splitlines():
        h = line.find('#')
        if h >= 0:
            out.append(line[h:])
    return out


def strip_c_comments_and_strings(text):
    """Return `text` with every comment and string literal replaced by a space.

    Used to build the symbol universe: a name that only ever appears inside a
    comment is exactly what this gate is looking for, so counting comment text
    as "the symbol exists" made the gate pass every mutation.  Measured: with
    comments included, re-adding a fictitious `aead_poly1305_blocks_soft` left
    the gate at PASS.
    """
    out = list(text)
    i = 0
    n = len(text)

    def blank(a, b):
        for k in range(a, min(b, n)):
            if out[k] != '\n':
                out[k] = ' '

    while i < n:
        c = text[i]
        if c == '/' and i + 1 < n and text[i + 1] == '/':
            j = text.find('\n', i)
            if j < 0:
                j = n
            blank(i, j)
            i = j
        elif c == '/' and i + 1 < n and text[i + 1] == '*':
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            blank(i, j)
            i = j
        elif c == '"' or c == "'":
            quote = c
            j = i + 1
            while j < n:
                if text[j] == '\\':
                    j += 2
                    continue
                if text[j] == quote:
                    j += 1
                    break
                j += 1
            blank(i, j)
            i = j
        else:
            i += 1
    return ''.join(out)


def build_symbol_universe(extra_roots=()):
    names = set()
    for path in code_files(tuple(SYMBOL_ROOTS) + tuple(extra_roots)):
        try:
            text = io.open(path, encoding='utf-8', errors='replace').read()
        except OSError:
            continue
        if path.endswith('.py') or path.endswith('.sh'):
            body = '\n'.join(
                line.split('#', 1)[0] for line in text.splitlines())
        else:
            body = strip_c_comments_and_strings(text)
        for m in re.finditer(r'\baead_[A-Za-z0-9_]+', body):
            names.add(m.group(0))
    return names


def family_has_member(family_prefix, names):
    pref = family_prefix
    for n in names:
        if n.startswith(pref):
            return True
    return False


def main():
    global CHECKED
    args = sys.argv[1:]
    verbose = '--verbose' in args or '-v' in args

    # --src DIR: scan DIR instead of the default roots.  The usage advertises
    # it as the scan target ([--src DIR]); it replaces COMMENT_ROOTS, it does
    # not add to them -- a caller passing --src expects exactly that subtree.
    # (Implementing it as an addition made --src bench still scan everything,
    # so the flag appeared to do nothing while the usage promised a scope.)
    extra = []
    i = 0
    while i < len(args):
        if args[i] in ('--src', '-s') and i + 1 < len(args):
            extra.append(args[i + 1])
            i += 2
        else:
            i += 1
    if extra:
        roots = tuple(dict.fromkeys(extra))
        for r in roots:
            if not os.path.isdir(r):
                print('RESULT: FAIL -- --src %r is not a directory; the scan '
                      'would silently check nothing' % r)
                return 1
    else:
        roots = COMMENT_ROOTS
    universe = build_symbol_universe(extra)

    for path in code_files(roots):
        rel = os.path.relpath(path, ROOT).replace('\\', '/')
        if rel in EXEMPT_FILES:
            continue
        try:
            text = io.open(path, encoding='utf-8', errors='replace').read()
        except OSError:
            continue
        if path.endswith('.py'):
            comments = python_comments(text)
        else:
            comments = strip_c_comments(text)

        seen = set()
        for block in comments:
            lowered = block.lower()
            if any(m in lowered for m in NON_CLAIM_MARKERS):
                # History or proposal: the name is explicitly described as
                # absent, so it is not a claim that it exists.
                continue
            for m in SYM_RE.finditer(block):
                raw = m.group(0)
                if raw in seen:
                    continue
                seen.add(raw)
                if raw.endswith(FILENAME_SUFFIXES):
                    # A filename, not a symbol.
                    continue
                CHECKED += 1
                if raw.endswith('_*'):
                    pref = raw[:-1]          # keep the trailing underscore
                    if not family_has_member(pref, universe):
                        FAILURES.append((rel, raw, 'no member of this family'))
                else:
                    if raw not in universe:
                        FAILURES.append((rel, raw, 'symbol not in tree'))
                    elif verbose:
                        print('  OK    %-40s %s' % (os.path.basename(rel), raw))

    print()
    print('== comment symbol gate (checked %d distinct name(s))' % CHECKED)
    for rel, raw, why in FAILURES:
        print('  FAIL  %s: %s (%s)' % (rel, raw, why))
    if FAILURES:
        print('\nRESULT: FAIL (%d unresolvable comment symbol(s))' % len(FAILURES))
        return 1
    # A run that resolved zero names proves nothing: an unreadable tree, a
    # changed SYM_RE, or a COMMENT_ROOTS that no longer matches the layout all
    # produce this state and would otherwise report PASS.  build-all's
    # run_stage only reads the exit status, so PASS here means "verified".
    if CHECKED == 0:
        print('\nRESULT: FAIL -- zero comment symbols were checked; the scan is '
              'not working (COMMENT_ROOTS=%s)' % (COMMENT_ROOTS,))
        return 1
    print('RESULT: PASS')
    return 0


if __name__ == '__main__':
    sys.exit(main())

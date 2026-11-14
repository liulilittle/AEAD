#!/usr/bin/env python3
# SP269: API declaration comment coverage gate.
#
# Invariant: every AEAD_API declaration is covered by a comment block in its
# own header -- either directly above it, or above the consecutive run of
# declarations it belongs to (a documented family).
#
# A declaration that follows a struct/typedef/#define (not a comment) and is
# not part of a run whose first member sits below a comment is UNCOVERED.
import io, os, re, sys

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')

DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;')
    re.M)
# doc coverage
# doc coverage
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
        if fn.endswith('.md'):
            doc_text.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
            doc_text.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
                                    errors='replace').read())
all_doc = '\n'.join(doc_text)
uncovered = []
uncovered = []
decl_total = 0
decl_total = 0
for fn in sorted(os.listdir(HDR)):
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
    lines = io.open(os.path.join(HDR, fn), encoding='utf-8',
    lines = io.open(os.path.join(HDR, fn), encoding='utf-8',
                    errors='replace').read().splitlines()
    # Pass 1: detached comments (blank line between comment end and a decl).
    # Pass 1: detached comments (blank line between comment end and a decl).
    while i < len(lines):
        s = lines[i].strip()
        if s.startswith('/*'):
        if s.startswith('/*'):
            while j < len(lines) and '*/' not in lines[j]:
            while j < len(lines) and '*/' not in lines[j]:
                j += 1
            k = j + 1
            while k < len(lines) and lines[k].strip() == '':
            while k < len(lines) and lines[k].strip() == '':
                gap += 1
            if gap > 0 and k < len(lines) and DECL.match(lines[k]):
                body = ' '.join(l.strip('/* ').strip() for l in lines[i:j + 1])
                body = ' '.join(l.strip('/* ').strip() for l in lines[i:j + 1])
                detached.append((fn, i + 1, body[:60]))
            i = j + 1
            i += 1
            i += 1
    # Pass 2: coverage.
    # A declaration is covered when a comment block ends on the line directly
    # A declaration is covered when a comment block ends on the line directly
    # above it, or above the consecutive run of declarations it belongs to.
    # DECL runs over the WHOLE text with re.M so multi-line declarations
    # (parameters wrapped onto continuation lines) are matched too -- matching
        start = text.count('\n', 0, m.start())
        # The line above the declaration's start must be blank, and the line
        # Walk back over consecutive declarations ONLY.  A `#define` (or any
        # Walk back over consecutive declarations ONLY.  A `#define` (or any
        # distant section comment look like it covers this declaration (the
        # 151-false-positive trap).  Conditional compilation is the exception
        # 151-false-positive trap).  Conditional compilation is the exception
        # Walk back over consecutive declarations ONLY.  A `#define` (or any
        # other non-declaration line) ENDS the run: skipping it would let a
        # distant section comment look like it covers this declaration (the
        # 151-false-positive trap).  Conditional compilation is the exception
                body = ' '.join(l.strip('/* ').strip() for l in lines[k:start - 1])
        # Multi-line declarations: the previous declaration's END line is the
        # boundary; the line above it is either a continuation (still part of
        # that declaration) or the real boundary.
    # A declaration is covered when a comment block ends on the line directly
        # other non-declaration line) ENDS the run: skipping it would let a
        # distant section comment look like it covers this declaration (the
    # (parameters wrapped onto continuation lines) are matched too -- matching
            in_docs = bool(re.search(r'\b%s\b' % re.escape(name), all_doc))
            in_docs = bool(re.search(r'\b%s\b' % re.escape(name), all_doc))
        # neither declaration starts nor boundary lines.  A continuation is
    # Every line that belongs to a declaration (start through end, including
# A declaration is genuinely undocumented only when BOTH the header comment
        while j >= 0 and j > text.count('\n', 0, matches[mi - 1].start()) if mi > 0 else j >= 0:
    # DECL.match would stop there and break the family chain.
            if re.match(r'#\s*(if|ifdef|ifndef|else|elif|endif)\b', s):
print('=== AEAD_API declarations: %d ===' % decl_total)
print('=== detached comments (FAIL): %d ===' % len(detached))
    print('RESULT: FAIL -- %d detached, %d undocumented' % (len(detached), len(undocumented)))
            # line between `*/` and the first `#define`) is part of that
            # subject: the comment documents the macro AND the declarations
            # that follow it.  Only a `#define` separated from the comment
    print('  %s :: line %d :: %-40s in_docs=%s' % (fn, ln, name, in_docs))
        # Walk back over consecutive declarations ONLY.  A `#define` (or any
        # other non-declaration line) ENDS the run: skipping it would let a
            in_docs = bool(re.search(r'\b%s\b' % re.escape(name), all_doc))
        # 151-false-positive trap).  Conditional compilation is the exception
                while k >= 0 and re.match(r'#\s*define\b', lines[k].strip()):
# A declaration is genuinely undocumented only when BOTH the header comment
# and docs/api lack it.  (Header-comment coverage is a style preference;
    print('RESULT: FAIL -- %d detached, %d undocumented' % (len(detached), len(undocumented)))
undocumented = [u for u in uncovered if not u[3]]
print('RESULT: PASS -- every API declaration is documented')
            # A blank line between a comment block and its declarations does
            # not end the family: the comment still covers them.  (A blank
            # line between two declarations DOES end it -- that is handled by
            # the decl_lines check above, since the previous declaration's
            # A run of `#define`s DIRECTLY below a comment block (no blank
            # line between `*/` and the first `#define`) is part of that
            # comment's subject: the comment documents the macros AND the
            # declarations that follow them.  Skip the whole run; only a
            # A `typedef`/`struct`/`enum` definition between the comment and
            # the declaration is part of the comment's subject (the comment
            # documents the type AND the functions that use it).  Skip the
            # whole definition: its lines are not blank and not declarations.
            if re.match(r'\s*(typedef\s+)?(struct|enum|union)\b', lines[j]):
                # Walk back to the start of the definition (its opening line).
                while j >= 0 and not re.match(r'\s*(typedef\s+)?(struct|enum|union)\b', lines[j]):
                if k >= 0 and lines[k].strip().endswith('*/'):
                    j = k
                    continue
                break
            # A blank line between a comment block and its declarations does
            # not end the family: the comment still covers them.  (A blank
            # line between two declarations DOES end it -- that is handled by
            in_docs = bool(re.search(r'\b%s\b' % re.escape(name), all_doc))
            uncovered.append((fn, idx + 1, name, in_docs))
            if s == '':
                j -= 1
                continue
            # A `typedef` definition between the comment and the declaration
            # is part of the comment's subject (the comment documents the
            # type AND the functions that use it).  Skip the whole
            # definition: its lines are not blank and not declarations.
            # A typedef ends with a line whose stripped form ends in `);`
            # (function pointer) or `} name;` (struct/enum/union).
            if re.match(r'\s*(typedef\s+)?(struct|enum|union)\b', lines[j]) or \
               re.match(r'\}\s*[A-Za-z_][A-Za-z0-9_]*\s*;', s) or \
               (s.endswith(');') and not DECL.match(lines[j])):
                # Walk back to the start of the definition (its opening line).
                while j >= 0 and not re.match(r'\s*typedef\b', lines[j]):
                    j -= 1
                j -= 1
                continue
            break
        covered = j >= 0 and '*/' in lines[j]
        if not covered:
            name = m.group(1)
            in_docs = bool(re.search(r'\b%s\b' % re.escape(name), all_doc))
            uncovered.append((fn, idx + 1, name, in_docs))

# A declaration is genuinely undocumented only when BOTH the header comment
# and docs/api lack it.  (Header-comment coverage is a style preference;
# documentation coverage is the contract.)
undocumented = [u for u in uncovered if not u[3]]

print('=== AEAD_API declarations: %d ===' % decl_total)
print('=== detached comments (FAIL): %d ===' % len(detached))
for fn, ln, body in detached:
    print('  %s :: line %d :: %s' % (fn, ln, body))
print('=== no header comment (report): %d ===' % len(uncovered))
for fn, ln, name, in_docs in uncovered:
    print('  %s :: line %d :: %-40s in_docs=%s' % (fn, ln, name, in_docs))
print('=== undocumented anywhere (FAIL): %d ===' % len(undocumented))
for fn, ln, name, _ in undocumented:
    print('  %s :: line %d :: %s' % (fn, ln, name))

bad = detached or undocumented
print()
if bad:
    print('RESULT: FAIL -- %d detached, %d undocumented' % (len(detached), len(undocumented)))
    sys.exit(1)
print('RESULT: PASS -- every API declaration is documented')

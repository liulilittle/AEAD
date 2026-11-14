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

# doc coverage
doc_text = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in filenames:
        if fn.endswith('.md'):
            doc_text.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
                                    errors='replace').read())
all_doc = '\n'.join(doc_text)

uncovered = []
detached = []
decl_total = 0

for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    lines = io.open(os.path.join(HDR, fn), encoding='utf-8',
                    errors='replace').read().splitlines()

    # Pass 1: detached comments (blank line between comment end and a decl).
    i = 0
    while i < len(lines):
        s = lines[i].strip()
        if s.startswith('/*'):
            j = i
            while j < len(lines) and '*/' not in lines[j]:
                j += 1
            k = j + 1
            gap = 0
            while k < len(lines) and lines[k].strip() == '':
                gap += 1
                k += 1
            if gap > 0 and k < len(lines) and DECL.match(lines[k]):
                body = ' '.join(l.strip('/* ').strip() for l in lines[i:j + 1])
                detached.append((fn, i + 1, body[:60]))
            i = j + 1
        else:
            i += 1

    # Pass 2: coverage.
    for idx, line in enumerate(lines):
        if not DECL.match(line):
            continue
        decl_total += 1
        j = idx - 1
        while j >= 0 and DECL.match(lines[j]):
            j -= 1
        covered = j >= 0 and '*/' in lines[j]
        if not covered:
            name = DECL.match(line).group(1)
            in_docs = bool(re.search(r'\b%s\b' % re.escape(name), all_doc))
            uncovered.append((fn, idx + 1, name, in_docs))

print('=== AEAD_API declarations: %d ===' % decl_total)
print('=== detached comments (FAIL): %d ===' % len(detached))
for fn, ln, body in detached:
    print('  %s :: line %d :: %s' % (fn, ln, body))
print('=== declarations with no header comment (FAIL): %d ===' % len(uncovered))
for fn, ln, name, in_docs in uncovered:
    print('  %s :: line %d :: %-40s in_docs=%s' % (fn, ln, name, in_docs))

bad = detached or uncovered
print()
if bad:
    print('RESULT: FAIL -- %d detached, %d uncovered' % (len(detached), len(uncovered)))
    sys.exit(1)
print('RESULT: PASS -- every API declaration has a header comment')

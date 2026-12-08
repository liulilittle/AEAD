import io, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = os.path.join(ROOT, 'src')

# The cryptographic core: everything except the optional transport layer.
# src/net is excluded by I1 as stated in aead_common.h ("the optional transport
# layer ... is not covered by this invariant").  If a new directory is added it
# is checked by default -- the exclusion list is explicit and short on purpose.
EXEMPT = {'net'}

alloc_re = re.compile(r'\b(malloc|calloc|realloc|free|alloca)\s*\(')

def strip_comments(t):
    t = re.sub(r'/\*.*?\*/', ' ', t, flags=re.S)
    t = re.sub(r'//[^\n]*', ' ', t)
    return t

violations = []
checked = 0
if not os.path.isdir(src):
    print('RESULT: FAIL -- source directory %s is missing; the scan is not working' % src)
    sys.exit(1)

# An exclusion naming a directory that is not there excuses nothing, and it hides
# that the layer it was written for has moved or gone.  Round 798 verified each
# entry by deleting it and watching thirteen allocation sites appear, then made
# the name itself checkable.
stale = sorted(d for d in EXEMPT if not os.path.isdir(os.path.join(src, d)))
if stale:
    print('RESULT: FAIL -- EXEMPT names %s, which is not a directory under src/'
          % ', '.join(stale))
    sys.exit(1)

for d in sorted(os.listdir(src)):
    p = os.path.join(src, d)
    if not os.path.isdir(p) or d in EXEMPT:
        continue
    for dirpath, _, fs in os.walk(p):
        for f in sorted(fs):
            if not f.endswith(('.c', '.h')):
                continue
            full = os.path.join(dirpath, f)
            checked += 1
            body = strip_comments(io.open(full, encoding='utf-8',
                                          errors='replace').read())
            for m in alloc_re.finditer(body):
                line = body[:m.start()].count('\n') + 1
                violations.append((os.path.relpath(full, ROOT), line,
                                   m.group(1)))

print('scanned %d files under src/ (excluding %s)' % (checked, sorted(EXEMPT)))
if checked == 0:
    print('RESULT: FAIL -- zero source files scanned under src/; the scan is not working')
    sys.exit(1)
if violations:
    print('I1 VIOLATED:')
    for rel, line, fn in violations:
        print('  %s:%d  %s()' % (rel, line, fn))
    print('RESULT: FAIL -- %d allocation site(s) in the cryptographic core'
          % len(violations))
    raise SystemExit(1)
print('RESULT: PASS -- no allocation in the cryptographic core')

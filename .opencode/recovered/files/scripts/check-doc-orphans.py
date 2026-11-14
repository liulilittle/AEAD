#!/usr/bin/env python3
# SP265: orphan-macro report.
#
# Reports public macros that appear ONLY in their own header: not in docs,
# not in src/, not in tests/, not in bench/. Such a macro is neither
# documented nor consumed -- it is either dead weight or an unpublished API
# promise.
#
# This is a REPORT, not a failure: a macro may be intentional API surface
# (SP260 whitelists ten of them). The report exists so the set is visible and
# each entry can be justified or removed.
import io, os, re, sys

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
SRC = os.path.join(ROOT, 'src')
TESTS = os.path.join(ROOT, 'tests')
DOCS = os.path.join(ROOT, 'docs')
BENCH = os.path.join(ROOT, 'bench')
EXAMPLES = os.path.join(ROOT, 'examples')
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
DEFINE = re.compile(r'#define\s+([A-Z][A-Z0-9_]*)', re.M)
DEFINE = re.compile(r'#define\s+([A-Z][A-Z0-9_]*)', re.M)
# Macros already justified in check-doc-macro-usage.py's WHITELIST.
# The justified-macro list lives in check-doc-macro-usage.py as WHITELIST
    'AEAD_AES_BCAST_BYTES', 'AEAD_ARIA_KEY_PAD_BYTES', 'AEAD_ARIA_MAX_KEY_SIZE',
# justified there is justified here, and a new entry needs a reason in one
# place only.  check-doc-macro-usage.py has a __main__ guard, so importing it
    'AEAD_TLS13_SCHEDULE_ALIGN', 'AEAD_TLS_HRR_RANDOM_BYTES',
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check_doc_macro_usage import WHITELIST  # noqa: E402

KNOWN = set(WHITELIST)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
for fn in sorted(os.listdir(HDR)):
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in DEFINE.finditer(t):
        hdr.setdefault(m.group(1), fn)

def all_text(base, exts=('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
    out = []
    if not os.path.isdir(base):
        return ''
    for dirpath, dirnames, filenames in os.walk(base):
        dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
        for fn in filenames:
            if fn.endswith(exts):
                try:
                    out.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
                                       errors='replace').read())
                except Exception:
                    pass
    return '\n'.join(out)

src_txt = all_text(SRC)
tests_txt = all_text(TESTS)
docs_txt = all_text(DOCS)
bench_txt = all_text(BENCH)

def is_guard(n):
    return n.endswith('_H') or n.endswith('_H_INCLUDED')

orphans = []
for n, fn in sorted(hdr.items()):
    if is_guard(n):
        continue
    pat = r'\b%s\b' % re.escape(n)
    if re.search(pat, src_txt):
        continue
    if re.search(pat, tests_txt):
        continue
    if re.search(pat, docs_txt):
        continue
    if re.search(pat, bench_txt):
        continue
    orphans.append((n, fn))

print('=== macros used only in their own header: %d ===' % len(orphans))
for n, fn in orphans:
    tag = 'KNOWN (whitelisted elsewhere)' if n in KNOWN else 'NEW'
    print('  %-42s %-24s %s' % (n, fn, tag))

new = [n for n, _ in orphans if n not in KNOWN]
print()
print('=== not in the SP260 whitelist: %d ===' % len(new))
for n in new:
    print('  %s' % n)

# A new orphan is a finding worth acting on; a known one is already justified.
if new:
    print()
    print('RESULT: FAIL -- %d new orphan(s) need a reason or removal' % len(new))
    sys.exit(1)
print('RESULT: PASS -- every orphan is justified in the SP260 whitelist')


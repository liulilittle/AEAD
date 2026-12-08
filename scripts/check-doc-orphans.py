#!/usr/bin/env python3
# SP265: orphan-macro report.
#
# Reports public macros that appear ONLY in their own header: not in docs,
# not in src/, not in tests/, not in bench/. Such a macro is neither
# documented nor consumed -- it is either dead weight or an unpublished API
# promise.
#
# This is a REPORT, not a failure: a macro may be intentional API surface and
# listed in KNOWN below. The report exists so the set is visible and each entry
# can be justified or removed.
import io, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HDR = os.path.join(ROOT, 'include/aead')
SRC = os.path.join(ROOT, 'src')
TESTS = os.path.join(ROOT, 'tests')
DOCS = os.path.join(ROOT, 'docs')
BENCH = os.path.join(ROOT, 'bench')

# Only tracked content counts as "documented" or "consumed".  docs/ on the
# author's disk holds 258 internal .md files that a clean clone does not have;
# reading them would let a private note about a macro clear an orphan, so the
# gate would report a different set locally than in CI.  Round 796 measured
# both gates that read docs/ and found this one and check-doc-macro-usage
# contaminated this way.
def tracked_paths():
    try:
        out = subprocess.run(['git', '-C', ROOT, 'ls-files'],
                             capture_output=True, text=True).stdout
    except OSError:
        return None
    return {line.strip() for line in out.splitlines() if line.strip()}


TRACKED = tracked_paths()

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

DEFINE = re.compile(r'#define\s+([A-Z][A-Z0-9_]*)', re.M)

# Macros that are orphaned in tracked content but are intentional API surface.
# Each entry must be a macro that exists in a header and that the gate would
# otherwise report: round 797 emptied this set and re-added the entries one at a
# time, and of the ten that used to be here only six changed the verdict.  The
# other four are gone -- three (HKDF_MAX_OUT_BYTES, HMAC_CTX_ALIGN,
# TLS13_SCHEDULE_ALIGN) appear in tracked API pages so they never reach the
# orphan test, and TLS_HRR_RANDOM_BYTES is not defined in any header at all.
KNOWN = {
    'AEAD_AES_BCAST_BYTES', 'AEAD_ARIA_KEY_PAD_BYTES', 'AEAD_ARIA_MAX_KEY_SIZE',
    'AEAD_POLY1305_KEY_BYTES', 'AEAD_POLY1305_TAG_BYTES',
    'AEAD_TLS_HS_MSG_HELLO_REQUEST',
}

hdr = {}
if not os.path.isdir(HDR):
    print('RESULT: FAIL -- header directory %s is missing; the scan is not working' % HDR)
    sys.exit(1)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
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
                p = os.path.join(dirpath, fn)
                rel = os.path.relpath(p, ROOT).replace('\\', '/')
                if TRACKED is not None and rel not in TRACKED:
                    continue
                try:
                    out.append(io.open(p, encoding='utf-8',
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
    tag = 'KNOWN' if n in KNOWN else 'NEW'
    print('  %-42s %-24s %s' % (n, fn, tag))

new = [n for n, _ in orphans if n not in KNOWN]
print()
print('=== orphaned but not listed in KNOWN: %d ===' % len(new))
for n in new:
    print('  %s' % n)

# A whitelist entry that no header defines is stale: it excuses nothing, and it
# hides the fact that the macro once lived here.  Round 797 found four of the ten
# entries in this state, one of them naming a macro the tree never defines.
stale = sorted(n for n in KNOWN if n not in hdr)
if stale:
    print()
    print('=== whitelist entries no header defines: %d ===' % len(stale))
    for n in stale:
        print('  %s' % n)
    print('RESULT: FAIL -- %d stale whitelist entr(ies); drop them or restore '
          'the macro' % len(stale))
    sys.exit(1)

# A new orphan is a finding worth acting on; a known one is already justified.
if new:
    print()
    print('RESULT: FAIL -- %d new orphan(s) need a reason or removal' % len(new))
    sys.exit(1)
if not hdr:
    print('RESULT: FAIL -- zero macros examined; the macro scan is not working')
    sys.exit(1)
print('RESULT: PASS -- every orphan is listed in KNOWN')

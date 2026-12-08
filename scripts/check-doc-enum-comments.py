#!/usr/bin/env python3
# SP268: enum member comment placement gate.
#
# Invariant: an enum member's comment is a TRAILING comment on the member's
# own line.  A standalone /* ... */ line inside an enum body is allowed only
# as a GROUP HEADER (it introduces the members below it, and names no member).
# A standalone comment that names a member-like identifier is a drift: it
# documents a member while sitting on its own line.
import io, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HDR = os.path.join(ROOT, 'include/aead')

ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*,?\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

# A member-like identifier: AEAD_* (the enum's own naming scheme).
MEMBERISH = re.compile(r'\bAEAD_[A-Z0-9_]{2,}\b')

drift = []
headers = []
total = 0
members_total = 0

if not os.path.isdir(HDR):
    print('RESULT: FAIL -- header directory %s is missing; the scan is not working' % HDR)
    sys.exit(1)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(t):
        body = m.group(2)
        total += 1
        member_lines = set()
        for mm in MEMBER.finditer(body):
            members_total += 1
            if mm.group('comment'):
                member_lines.add(body.count('\n', 0, mm.start()))
        lines = body.splitlines()
        for ln, line in enumerate(lines):
            if '/*' not in line or ln in member_lines:
                continue
            # Multi-line comment opener: the block continues on later lines.
            if line.count('/*') > line.count('*/'):
                continue
            s = line.strip()
            inner = s.replace('/*', ' ').replace('*/', ' ')
            if MEMBERISH.search(inner):
                drift.append((fn, m.group(3), s[:70]))
            else:
                headers.append((fn, m.group(3), s[:70]))

print('=== enums scanned: %d, members: %d ===' % (total, members_total))
print('=== standalone group headers (allowed): %d ===' % len(headers))
for fn, st, s in headers:
    print('  %-22s %-28s %s' % (fn, st, s))
print('=== detached comments naming a member-like identifier (FAIL): %d ==='
      % len(drift))
for fn, st, s in drift:
    print('  %s :: %s :: %s' % (fn, st, s))

if drift:
    print()
    print('RESULT: FAIL -- %d detached member comment(s)' % len(drift))
    sys.exit(1)
print()
if total == 0:
    print('RESULT: FAIL -- zero enums scanned; the scan is not working')
    sys.exit(1)
print('RESULT: PASS -- every enum member comment sits on its member\'s line')

#!/usr/bin/env python3
# SP268: enum member comment placement gate.
#
# Invariant: an enum member's comment is a TRAILING comment on the member's
# own line.  A standalone /* ... */ line inside an enum body is allowed only
# as a GROUP HEADER (it introduces the members below it, and names no member).
# A standalone comment that names a member-like identifier is a drift: it
# documents a member while sitting on its own line.
import io, os, re, sys

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*,?\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    r'(?:/\*\s*(?P<comment>.*?)\s*\*/)?[ \t]*,?[ \t]*$',
    re.M)
# A member-like identifier: AEAD_* (the enum's own naming scheme).  The
# trailing part may be a single character (AEAD_A, AEAD_B) -- requiring two
# or more would let a detached comment on a short-named member pass as a
    """Split an enum body line into member parts.
MEMBERISH = re.compile(r'\bAEAD_[A-Z0-9_]+\b')
    A line may hold several members ("A, B, C" or "A = 1, B = 2"), so the
    single-member MEMBER pattern alone misses every member after the first.
    Commas inside a /* ... */ comment do not split; a part that is a pure
    comment is dropped (it is a member's trailing comment, already captured
    by that member's own match).
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(t):
        body = m.group(2)
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(t):
        if not in_comment and line.startswith('/*', i):
            members_total += 1
            if mm.group('comment'):
                member_lines.add(body.count('\n', 0, mm.start()))
        lines = body.splitlines()
        if in_comment and line.startswith('*/', i):
                member_lines.add(body.count('\n', 0, mm.start()))
        lines = body.splitlines()
            # Multi-line comment opener: the block continues on later lines.
            if '/*' not in line or ln in member_lines:
                continue
            # Multi-line comment opener: the block continues on later lines.
            inner = s.replace('/*', ' ').replace('*/', ' ')
            if MEMBERISH.search(inner):
                drift.append((fn, m.group(3), s[:70]))
            inner = s.replace('/*', ' ').replace('*/', ' ')
                headers.append((fn, m.group(3), s[:70]))
                drift.append((fn, m.group(3), s[:70]))
print('=== enums scanned: %d, members: %d ===' % (total, members_total))
print('=== standalone group headers (allowed): %d ===' % len(headers))
for fn, st, s in headers:
print('=== enums scanned: %d, members: %d ===' % (total, members_total))
print('=== detached comments naming a member-like identifier (FAIL): %d ==='
# trailing part may be a single character (AEAD_A, AEAD_B) -- requiring two
# or more would let a detached comment on a short-named member pass as a
print('=== detached comments naming a member-like identifier (FAIL): %d ==='
MEMBERISH = re.compile(r'\bAEAD_[A-Z0-9_]+\b')
for fn, st, s in drift:
    print('  %s :: %s :: %s' % (fn, st, s))
    print('RESULT: FAIL -- %d detached member comment(s)' % len(drift))
    sys.exit(1)
members_total = 0
print('RESULT: PASS -- every enum member comment sits on its member\'s line')
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
print('RESULT: PASS -- every enum member comment sits on its member\'s line')
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(t):
        body = m.group(2)
        total += 1
        member_lines = set()
        for ln, line in enumerate(body.splitlines()):
        for ln, line in enumerate(body.splitlines()):
            if not s or s.startswith('/*') or s.startswith('*'):
                continue
            for part in split_members(line):
            for pi, part in enumerate(parts):
                ps = part.strip()
                    continue
                mm = MEMBER.match(part)
                # A pure-comment part is the trailing comment of the
                # preceding member on the same line.  split_members() cut the
                # line at the comma BEFORE the comment, so the member part
                # alone has no comment group; the comment belongs to it.
                if ps.startswith('/*') and ps.endswith('*/'):
                    if pi > 0 and MEMBER.match(parts[pi - 1]):
                        mm = MEMBER.match(prev)
            if '/*' not in line or ln in member_lines:
                            members_total += 1
            # Multi-line comment opener: the block continues on later lines.
            if line.count('/*') > line.count('*/'):
                mm = MEMBER.match(part)
                if mm.group('comment'):
            inner = s.replace('/*', ' ').replace('*/', ' ')
            if MEMBERISH.search(inner):
                drift.append((fn, m.group(3), s[:70]))
            if '/*' not in line or ln in member_lines:
                headers.append((fn, m.group(3), s[:70]))
            # Multi-line comment opener: the block continues on later lines.
print('=== enums scanned: %d, members: %d ===' % (total, members_total))
print('=== standalone group headers (allowed): %d ===' % len(headers))
            s = line.strip()
            inner = s.replace('/*', ' ').replace('*/', ' ')
print('=== detached comments naming a member-like identifier (FAIL): %d ==='
                drift.append((fn, m.group(3), s[:70]))
for fn, st, s in drift:
                headers.append((fn, m.group(3), s[:70]))

print('=== enums scanned: %d, members: %d ===' % (total, members_total))
print('=== standalone group headers (allowed): %d ===' % len(headers))
    print('RESULT: FAIL -- %d detached member comment(s)' % len(drift))
    print('  %-22s %-28s %s' % (fn, st, s))
print('=== detached comments naming a member-like identifier (FAIL): %d ==='
print('RESULT: PASS -- every enum member comment sits on its member\'s line')
for fn, st, s in drift:
    print('  %s :: %s :: %s' % (fn, st, s))

if drift:
    print()
    print('RESULT: FAIL -- %d detached member comment(s)' % len(drift))

#!/usr/bin/env python3
# SP263: enum-definition consistency gate.
#
# Checks every `typedef enum ... { ... } name;` inlined in a doc code block:
#   1. the name exists in include/aead/*.h;
#   2. the member NAMES match the header;
#   3. the explicit VALUES match (a member written without `= N` is compared
#      against the header's value, so an omitted explicit value is accepted
#      only when the header's value is the implicit one);
#   4. the en and zh copies are identical.
#
# Member order is NOT required to match: an enum's members are a set, and a
# doc may list them in a different order. Names and values are the contract.
import io, os, re, sys

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)


def members_of(body):
    """Return {name: explicit_value_or_None}, preserving nothing else."""
    body = strip_comments(body)
    out = {}
    for f in body.split(','):
        f = re.sub(r'\s+', ' ', f).strip()
        if not f:
            continue
        if '=' in f:
            n, v = f.split('=', 1)
            out[n.strip()] = v.strip()
        else:
            out[f] = None
    return out


def resolve(members):
    """Turn explicit/implicit members into {name: int_value}."""
    out = {}
    nxt = 0
    for name, v in members.items():
        if v is None:
            out[name] = nxt
        else:
            m = re.match(r'^(\d+)$', v)
            if not m:
                return None
            out[name] = int(m.group(1))
        nxt = out[name] + 1
    return out


def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]


def enum_decls(blk):
    return [(m.group(3), members_of(m.group(2)))
            for m in ENUM.finditer(blk)]
            for m in ENUM.finditer(blk)]

hdr = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in ENUM.finditer(t):
        hdr[m.group(3)] = resolve(members_of(m.group(2)))

pairs = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if fn.endswith('.en.md'):
            en = os.path.join(dirpath, fn)
            pairs.append((en, os.path.join(dirpath, fn[:-6] + '.zh.md')))

# Enums that one side of a pair deliberately omits, keyed by the en/zh stem.
# `docs/api/aead_tls_handshake` zh defers `aead_tls_hs_state` to the header
# ("状态取值见头文件"), exactly as check-doc-pair-consistency.py records.
DEFERRED = {
    'docs/api/aead_tls_handshake': ('aead_tls_hs_state',),
}

missing = []
name_diffs = []
value_diffs = []
asym = []
checked = 0

for en, zh in pairs:
    if not os.path.exists(en):
        continue
    te = io.open(en, encoding='utf-8', errors='replace').read()
    tz = io.open(zh, encoding='utf-8', errors='replace').read() if os.path.exists(zh) else ''
    se = [x for b in blocks(te) for x in enum_decls(b)]
    sz = [x for b in blocks(tz) for x in enum_decls(b)]
    checked += len(se)

    for rel, decls in ((os.path.relpath(en, ROOT), se),
                       (os.path.relpath(zh, ROOT), sz)):
        for name, members in decls:
            if name not in hdr:
                missing.append((rel, name))
                continue
            got = resolve(members)
            if got is None:
                value_diffs.append((rel, name, members, 'unparseable value'))
                continue
            want = hdr[name]
            if set(got) != set(want):
                name_diffs.append((rel, name, sorted(got), sorted(want)))
            else:
                for k in sorted(got):
                    if got[k] != want[k]:
                        value_diffs.append((rel, name, (k, got[k]), (k, want[k])))

    # A DEFERRED entry must correspond to a real asymmetry: the two sides
        # Drop deliberately deferred enums before comparing. The key is the
    # identical.  An entry for a pair that is already identical is stale or
    # silently expanded and would suppress a future real drift.
    stem = os.path.relpath(en, ROOT)[:-len('.en.md')]
            return [x for x in decls if x[0] not in DEFERRED.get(stem, ())]
        # A DEFERRED entry must correspond to a real asymmetry: after dropping
        # the deferred enums the two sides must be identical, and at least one
        # deferred enum must actually be present (otherwise the entry is stale
        # or silently expanded and would suppress a future real drift).
            print('FAIL %s: DEFERRED entries %s do not correspond to an '
                  'en/zh asymmetry (the pair is already identical)'
                  % (rel, sorted(deferred_here)))
print('=== member-name mismatches: %d ===' % len(name_diffs))
            print('FAIL %s: DEFERRED entries %s are not present in either '
            asym.append((os.path.relpath(en, ROOT), se, sz))
                  % (rel, sorted(stale)))
            asym.append((os.path.relpath(en, ROOT), se, sz))
print('=== member-value mismatches: %d ===' % len(value_diffs))
            asym.append((os.path.relpath(en, ROOT), se, sz))
    print('  %s :: %s' % (rel, name))
print('=== member-name mismatches: %d ===' % len(name_diffs))
print('=== names missing from headers: %d ===' % len(missing))
print('=== en/zh asymmetric files: %d ===' % len(asym))
    print('    doc: %s' % got)
    print('    hdr: %s' % want)
print('=== member-value mismatches: %d ===' % len(value_diffs))
bad = missing or name_diffs or value_diffs or asym
    print('  %s :: %s' % (rel, name))
    print('    doc: %s' % (got,))
    print('RESULT: FAIL -- %d missing, %d name, %d value, %d asymmetric'
          % (len(missing), len(name_diffs), len(value_diffs), len(asym)))
for rel, a, b in asym:
print('RESULT: PASS -- %d enum declaration(s) match the headers, en/zh identical'
      % checked)
bad = missing or name_diffs or value_diffs or asym
print()
if bad:
    print('RESULT: FAIL -- %d missing, %d name, %d value, %d asymmetric'
          % (len(missing), len(name_diffs), len(value_diffs), len(asym)))
    sys.exit(1)
print('RESULT: PASS -- %d enum declaration(s) match the headers, en/zh identical'
      % checked)

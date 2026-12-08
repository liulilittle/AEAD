#!/usr/bin/env python3
# SP248: write the en/zh code-block consistency gate as a reusable script.
# It compares CODE (comments stripped) in fenced blocks of each en/zh pair.
# Deliberate differences (translated comments, intentional omission of a block
# the translation defers to the header) are whitelisted by pair+block index.
#
# SUPERSEDED by check-doc-pair-consistency.py; do not wire this file into any
# gate set.  It was named check-doc-pair-consistency.sh until round 802: the
# file has always been Python, and the .sh name made check-doc-gates.sh's
# extension dispatcher run it under bash, where it hangs instead of failing.
# This copy scans only docs/api (29 pairs) and therefore never sees
# the 7 pairs under docs/ and docs/guide/.  It also has no stale-whitelist
# check, so a whitelist entry that no longer matches a real difference would
# silently suppress future drift.  Kept only as a record of the SP248 shape.
import io, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
D = os.path.join(ROOT, 'docs/api')

# pair stem -> set of block indices whose CODE difference is deliberate.
WHITELIST = {
    'aead_tls_handshake': {1},   # zh defers the state enum to the header
}

def fences(path):
    txt = io.open(path, encoding='utf-8', errors='replace').read()
    blocks = []
    lines = txt.split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
        if m:
            fence = m.group(1)
            body = []
            i += 1
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
                i += 1
            blocks.append('\n'.join(body))
        i += 1
    return blocks

def code_only(block):
    b = re.sub(r'/\*.*?\*/', '', block, flags=re.S)
    out = []
    for ln in b.split('\n'):
        s = ln.strip()
        if not s or s.startswith('/*') or s.startswith('*') or s.startswith('//'):
            continue
        out.append(s)
    return out

def main():
    pairs = []
    for f in sorted(os.listdir(D)):
        if f.endswith('.en.md'):
            zh = f.replace('.en.md', '.zh.md')
            if os.path.isfile(os.path.join(D, zh)):
                pairs.append((f[:-6], f, zh))
    failures = 0
    for stem, en, zh in pairs:
        eb = fences(os.path.join(D, en))
        zb = fences(os.path.join(D, zh))
        if len(eb) != len(zb):
            print('FAIL %s: block count en=%d zh=%d' % (stem, len(eb), len(zb)))
            failures += 1
            continue
        for k in range(len(eb)):
            if code_only(eb[k]) != code_only(zb[k]) and k not in WHITELIST.get(stem, set()):
                print('FAIL %s block %d: code differs' % (stem, k))
                failures += 1
    if failures:
        print('RESULT: FAIL -- %d en/zh code block(s) differ' % failures)
        return 1
    print('RESULT: PASS -- %d en/zh pairs have identical code blocks' % len(pairs))
    return 0

if __name__ == '__main__':
    sys.exit(main())

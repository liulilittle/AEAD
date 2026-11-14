#!/usr/bin/env python3
# SP248: write the en/zh code-block consistency gate as a reusable script.
# It compares CODE (comments stripped) in fenced blocks of each en/zh pair.
# Deliberate differences (translated comments, intentional omission of a block
# the translation defers to the header) are whitelisted by pair+block index.
import io, os, re, sys

ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')

# pair stem -> set of block indices whose CODE difference is deliberate.
WHITELIST = {
    'docs/api/aead_tls_handshake': {1},   # zh defers the state enum to the header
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
        # A '#' comment (CMake/shell) is a translation, not code: strip it.
        # A '#' inside a string literal is not a comment, so only strip when
        # the '#' is preceded by start-of-line or whitespace.
        s = re.sub(r'(^|\s)#[^\n]*$', '', s)
    # Every directory that holds en/zh doc pairs: docs/api/*.md and docs/*.md.
    dirs = [os.path.join(ROOT, 'docs/api'), os.path.join(ROOT, 'docs')]
        if f.endswith('.en.md'):
            zh = f.replace('.en.md', '.zh.md')
            if os.path.isfile(os.path.join(D, zh)):
                pairs.append((f[:-6], f, zh))
    # Every directory that holds en/zh doc pairs: docs/api/*.md, docs/*.md and
    # docs/guide/*.md (SP249 added docs/; the guide subdirectory was missed).
                    # Prefix with the directory so the whitelist key is unique.
                    stem = os.path.relpath(D, ROOT) + '/' + f[:-6]
                    pairs.append((stem, os.path.join(D, f), os.path.join(D, zh)))
            print('FAIL %s: block count en=%d zh=%d' % (stem, len(eb), len(zb)))
        for f in sorted(os.listdir(D)):
            if f.endswith('.en.md'):
                zh = f.replace('.en.md', '.zh.md')
            if code_only(eb[k]) != code_only(zb[k]) and k not in WHITELIST.get(stem, set()):
            print('FAIL %s: block count en=%d zh=%d' % (stem, len(eb), len(zb)))
                    stem = os.path.relpath(D, ROOT) + '/' + f[:-6]
                    pairs.append((stem, os.path.join(D, f), os.path.join(D, zh)))
        print('RESULT: FAIL -- %d en/zh code block(s) differ' % failures)
            if code_only(eb[k]) != code_only(zb[k]) and k not in WHITELIST.get(stem, set()):
    print('RESULT: PASS -- %d en/zh pairs have identical code blocks' % len(pairs))
        # stale or silently expanded: it would suppress a future real drift.
        # Verify the whitelist matches the actual differences exactly.
            print('FAIL %s: block count en=%d zh=%d' % (stem, len(eb), len(zb)))
            failures += 1
    print('RESULT: PASS -- %d en/zh pairs have identical code blocks' % len(pairs))
                  'difference (stale or silently expanded)'
        differing = {k for k in range(len(eb)) if code_only(eb[k]) != code_only(zb[k])}
        # A whitelist entry that does NOT correspond to a real difference is
        # stale or silently expanded: it would suppress a future real drift.
        # Verify the whitelist matches the actual differences exactly.
        extra = wl - differing
        if extra:
            print('FAIL %s: whitelist entries %s do not correspond to a code '
                  'difference (stale or silently expanded)'
    print('RESULT: PASS -- %d en/zh pairs have identical code blocks' % len(pairs))
            failures += 1
        for k in sorted(differing - wl):
            print('FAIL %s block %d: code differs' % (stem, k))
            failures += 1
    if failures:
        print('RESULT: FAIL -- %d en/zh code block(s) differ' % failures)
        return 1
    print('RESULT: PASS -- %d en/zh pairs have identical code blocks' % len(pairs))
    return 0

if __name__ == '__main__':
    sys.exit(main())

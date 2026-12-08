#!/usr/bin/env python3
# SP248: write the en/zh code-block consistency gate as a reusable script.
# It compares CODE (comments stripped) in fenced blocks of each en/zh pair.
# Deliberate differences (translated comments, intentional omission of a block
# the translation defers to the header) are whitelisted by pair+block index.
import io, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
D = os.path.join(ROOT, 'docs/api')

# pair stem -> set of block indices whose CODE difference is deliberate.
WHITELIST = {
    'docs/api/aead_tls_handshake': {1},   # zh defers the state enum to the header
}

def fences(path):
    """Return [(lang, body), ...] for every fenced block, in document order."""
    txt = io.open(path, encoding='utf-8', errors='replace').read()
    blocks = []
    lines = txt.split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
        if m:
            fence = m.group(1)
            lang = m.group(2).lower()
            body = []
            i += 1
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
                i += 1
            blocks.append((lang, '\n'.join(body)))
        i += 1
    return blocks

# Languages in which a leading '#' starts a COMMENT.  In every other language a
# leading '#' is a preprocessor directive and is CODE.  Measured: this tree has
# 667 ```c blocks and 34 shell/CMake/batch blocks; treating '#' as a comment
# everywhere silently deleted every `#include`, `#define`, `#if` and `#pragma`
# line from the comparison, so a translation could rewrite a header name and
# the gate would still report PASS.
HASH_COMMENT_LANGS = frozenset((
    'sh', 'bash', 'shell', 'console', 'cmake', 'make', 'makefile',
    'bat', 'batch', 'powershell', 'ps1', 'yaml', 'yml', 'toml', 'ini',
    'python', 'py', 'ruby', 'perl', 'r',
))

def strip_line_comment(s):
    """Remove a trailing // comment, ignoring // inside string/char literals."""
    i = 0
    n = len(s)
    quote = None
    while i < n:
        c = s[i]
        if quote:
            if c == '\\':
                i += 2
                continue
            if c == quote:
                quote = None
        elif c in ('"', "'"):
            quote = c
        elif c == '/' and i + 1 < n and s[i + 1] == '/':
            return s[:i]
        i += 1
    return s

def code_only(block, lang='c'):
    b = re.sub(r'/\*.*?\*/', '', block, flags=re.S)
    out = []
    for ln in b.split('\n'):
        s = ln.strip()
        if not s or s.startswith('/*') or s.startswith('*') or s.startswith('//'):
            continue
        if lang in HASH_COMMENT_LANGS:
            # A '#' inside a string literal is not a comment, so only strip
            # when the '#' is preceded by start-of-line or whitespace.
            s = re.sub(r'(^|\s)#[^\n]*$', '', s)
            s = s.strip()
        else:
            s = strip_line_comment(s).strip()
        if s:
            out.append(s)
    return out

def main():
    # Every directory that holds en/zh doc pairs: docs/api/*.md, docs/*.md and
    # docs/guide/*.md (SP249 added docs/; the guide subdirectory was missed).
    dirs = [os.path.join(ROOT, 'docs/api'), os.path.join(ROOT, 'docs'),
            os.path.join(ROOT, 'docs/guide')]
    pairs = []
    for D in dirs:
        if not os.path.isdir(D):
            print('RESULT: FAIL -- doc directory %s is missing; the scan is not working' % D)
            return 1
        for f in sorted(os.listdir(D)):
            if f.endswith('.en.md'):
                zh = f.replace('.en.md', '.zh.md')
                if os.path.isfile(os.path.join(D, zh)):
                    # Prefix with the directory so the whitelist key is unique.
                    stem = os.path.relpath(D, ROOT) + '/' + f[:-6]
                    pairs.append((stem, os.path.join(D, f), os.path.join(D, zh)))
    failures = 0
    for stem, en, zh in pairs:
        eb = fences(en)
        zb = fences(zh)
        if len(eb) != len(zb):
            print('FAIL %s: block count en=%d zh=%d' % (stem, len(eb), len(zb)))
            failures += 1
            continue
        wl = WHITELIST.get(stem, set())
        differing = set()
        for k in range(len(eb)):
            if code_only(eb[k][1], eb[k][0]) != code_only(zb[k][1], zb[k][0]):
                differing.add(k)
            elif eb[k][0] != zb[k][0]:
                print('FAIL %s block %d: fence language en=%r zh=%r'
                      % (stem, k, eb[k][0], zb[k][0]))
                failures += 1
        # A whitelist entry that does NOT correspond to a real difference is
        # stale or silently expanded: it would suppress a future real drift.
        # Verify the whitelist matches the actual differences exactly.
        extra = wl - differing
        if extra:
            print('FAIL %s: whitelist entries %s do not correspond to a code '
                  'difference (stale or silently expanded)'
                  % (stem, sorted(extra)))
            failures += 1
        for k in sorted(differing - wl):
            print('FAIL %s block %d: code differs' % (stem, k))
            failures += 1
    if failures:
        print('RESULT: FAIL -- %d en/zh code block(s) differ' % failures)
        return 1
    if not pairs:
        print('RESULT: FAIL -- zero en/zh doc pairs found; the scan is not working')
        return 1
    print('RESULT: PASS -- %d en/zh pairs have identical code blocks' % len(pairs))
    return 0

if __name__ == '__main__':
    sys.exit(main())

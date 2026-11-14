#!/usr/bin/env python3
# SP434: confirm sp4_p1305_msg content and RFC 8439 Poly1305 tag.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/sp4/sp4_selftest.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# find sp4_p1305_msg declaration (may be empty or char array)
m = re.search(r'sp4_p1305_msg\s*\[[^\]]*\]\s*=\s*\{([^}]*)\}', s, re.S)
if m:
    print('sp4_p1305_msg: %s' % repr(m.group(1)))
else:
    # maybe declared as string literal
    m2 = re.search(r'sp4_p1305_msg\s*\[[^\]]*\]\s*=\s*"([^"]*)"', s, re.S)
    if m2:
        print('sp4_p1305_msg (string): %r' % m2.group(1))
    else:
        m3 = re.search(r'sp4_p1305_msg[^\n]*', s)
        print('sp4_p1305_msg raw: %s' % (m3.group(0) if m3 else 'NOT FOUND'))

# RFC 8439 section 2.5.2: msg = "Cryptographic Forum Research Group" (34 bytes)
# key = 85d6be7857556d337f4452fe42d506a80103808afb0db2fd4abff6af4149f51b
# tag = a8061dc1305136c6c22b8baf0c0127a9
msg = b'Cryptographic Forum Research Group'
print('RFC 8439 msg: %r (%d bytes)' % (msg, len(msg)))
print('sp4_p1305_msg == RFC msg: %s' % (m and m.group(1).strip() == ''))


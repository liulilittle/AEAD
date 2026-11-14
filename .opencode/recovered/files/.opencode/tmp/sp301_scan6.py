#!/usr/bin/env python3
import re
DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)
DECL_STAR = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ ]*\*) *([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)
for s in ['const char *aead_foo(int x);',
          'const char * aead_foo(int x);',
          'aead_status_t aead_foo(int x);']:
    m1 = DECL.search(s)
    m2 = DECL_STAR.search(s)
    print(repr(s))
    print('  DECL:      %r' % (m1.groups(),))
    print('  DECL_STAR: %r' % (m2.groups(),))


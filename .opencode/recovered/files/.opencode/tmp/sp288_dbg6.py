#!/usr/bin/env python3
# SP288: no AEAD_ALIGN field has a trailing comment in the real tree, so the
# latent defect is not triggered.  But the FIELD pattern's ^[ \t]* with re.M
# plus AEAD_ALIGN's \s* crossing newlines is still a structural hazard.
#
# More important: check whether FIELD's ^[ \t]* matches at a line start when
# the line is a CONTINUATION of a previous field (e.g. "int a,\n    b;").
# And check the multi-field line case: "int a, b;" -- does FIELD match?
import re
FIELD = re.compile(
    r'^[ \t]*(?:AEAD_ALIGN\([^)]*\)\s*)?'
    r'(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)
for s in ['    int a, b;',
          '    int a,\n        b;',
          '    int a; int b;',
          '    uint8_t a, b, c;']:
    m = FIELD.match(s)
    print('%r -> %s %s' % (s[:40], bool(m), m.groupdict() if m else ''))


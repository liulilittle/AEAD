#!/usr/bin/env python3
# SP298: the gate's clean() strips /* */ (re.sub(r'/\*.*?\*/', '', v)) so the
# trailing comments are removed.  Check that clean() handles these 4 doc values.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-macro-values.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
for v in ['(255u * 32u)   /* 8160 */', '(16u * 1024u * 1024u)   /* 16 MiB */',
          '0x00000001u  /* AEAD construction            */']:
    print('%r -> %r' % (v, g.clean(v)))


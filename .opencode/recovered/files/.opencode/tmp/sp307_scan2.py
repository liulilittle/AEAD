#!/usr/bin/env python3
# SP307: the "missing" snippets are .c references to .cpp files.  Is that a
# doc defect (wrong extension) or a legitimate reference (the file is .cpp)?
import io, os, re
ROOT = '/mnt/f/AEAD'
for rel in ['docs/guide/quickstart.en.md', 'docs/guide/streaming.en.md']:
    p = os.path.join(ROOT, rel)
    t = io.open(p, encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'.{0,60}snippet_cpp_(quickstart|streaming)\.c.{0,40}', t):
        print('%s :: %r' % (rel, m.group(0)))


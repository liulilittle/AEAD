#!/usr/bin/env python3
# SP302: check-doc-orphans.py KNOWN is a bare SET of 10 names, while
# check-doc-macro-usage.py WHITELIST is a DICT with reasons.  They are
# identical in membership but maintained in two places (C4-C6: no duplicated
# knowledge).  Also: orphans KNOWN has no reason field, so a reader cannot
# see WHY a macro is justified.
# Fix: make check-doc-orphans.py IMPORT the whitelist from check-doc-macro-usage.py.
# But check-doc-macro-usage.py has a __main__ guard, so importing is safe.
import io, os
p = os.path.join('/mnt/f/AEAD', 'scripts/check-doc-macro-usage.py')
s = io.open(p, encoding='utf-8', newline='').read()
print('has __main__ guard:', "if __name__ == '__main__':" in s)


#!/usr/bin/env python3
# SP290: examples/ references no public macro.  But the gate's all_text()
# scans 'docs' -- and docs/ documents macros (a doc mention IS a use per the
# gate's rule).  Does the gate's 'used' check count a macro mentioned in
# docs/ as used?  Yes (the header comment says "macros whose name appears in
# docs/ -- documenting it IS a use").
#
# So the remaining question: is there a directory with REAL code that
# all_text() misses?  'examples/' is the only one.  Since examples/ uses no
# public macro, the omission is harmless today -- but it is a latent defect
# (a future example using a macro would make it look unused).
#
# Also check: does all_text() scan 'include/aead/' itself?  No -- but the
# gate skips the macro's own header by basename.  A macro used in a DIFFERENT
# public header would count as used (correct).
print('examples/ uses no public macro -> omission harmless today')
print('latent defect: examples/ not scanned by all_text()')


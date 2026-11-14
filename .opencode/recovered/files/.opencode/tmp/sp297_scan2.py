#!/usr/bin/env python3
# SP297: 0 macros used only in another public header -> the include/ omission
# is harmless today.  But it is a latent defect: a macro used only in another
# public header would be reported as unused.
# Verify the gate's actual verdict for a synthetic case: a macro defined in
# a.h and used only in b.h.
import subprocess, os, shutil
ROOT = '/mnt/f/AEAD'
FIX = os.path.join(ROOT, '.opencode/tmp/sp297-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'include/aead'))
os.makedirs(os.path.join(FIX, 'src'))
# copy all real headers so the whitelist is satisfied
for f in os.listdir(os.path.join(ROOT, 'include/aead')):
    shutil.copy(os.path.join(ROOT, 'include/aead', f), os.path.join(FIX, 'include/aead'))
# add a macro used only in another header
with open(os.path.join(FIX, 'include/aead/zz.h'), 'w') as f:
    f.write('#define AEAD_ONLY_OTHER_HDR 1\n')
with open(os.path.join(FIX, 'include/aead/zz2.h'), 'w') as f:
    f.write('int x = AEAD_ONLY_OTHER_HDR;\n')
# run the gate
import importlib.util
spec = importlib.util.spec_from_file_location('g', os.path.join(ROOT, 'scripts/check-doc-macro-usage.py'))
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
# patch ROOT
g.ROOT = FIX
g.INC = os.path.join(FIX, 'include/aead')
rc = g.main()
print('rc:', rc)


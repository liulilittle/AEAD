#!/usr/bin/env python3
# SP298: the invocations are inside single-quoted shell strings:
#   wsl -e bash -lc 'cd /mnt/f/AEAD && ./scripts/build-wsl.sh release native --clean'
# The trailing "'" is part of the quoting, not an argument.  The gate's
# documented_invocations regex captures [^\s#`]+ which INCLUDES the quote.
# So the "rejected" hits are ARTIFACTS of the gate's own arg capture.
#
# Are the underlying flags real?  --clean IS accepted by build-wsl.sh (it has
# a --clean branch).  --log is accepted by qemu-matrix.sh/qemu-smoke.sh.
# The only real issue is the trailing quote being treated as part of the arg.
#
# This is a REAL gate defect: the arg capture should strip surrounding quotes.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-args.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import os
ROOT = '/mnt/f/AEAD'
for script, args in [('scripts/build-wsl.sh', ['release', 'native', "--clean'"]),
                     ('scripts/qemu-matrix.sh', ['--only', 'smoke', "--log", "build/qemu-matrix.log'"]),
                     ('scripts/qemu-smoke.sh', ['--log', "build/qemu-smoke.log'"])]:
    disp = g.dispatcher(os.path.join(ROOT, script))
    bad = [a for a in args if not g.arg_accepted(a, disp, None)]
    print('%s :: bad=%s' % (script, bad))


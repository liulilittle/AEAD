#!/usr/bin/env python3
# SP293: does check-doc-pair-consistency.py strip '#' comments?  If not,
# the quickstart block 4 difference should be reported.  Check the gate's
# strip_comments and its verdict.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-pair-consistency.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import inspect
print(inspect.getsource(g.strip_comments))


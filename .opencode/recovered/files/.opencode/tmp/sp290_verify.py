#!/usr/bin/env python3
# SP290: verify header_defines() now captures the full AEAD_VERSION_NUMBER.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-macro-values.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
hdr = g.header_defines()
print('AEAD_VERSION_NUMBER:', hdr.get('AEAD_VERSION_NUMBER'))


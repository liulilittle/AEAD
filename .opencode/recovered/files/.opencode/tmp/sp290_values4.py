#!/usr/bin/env python3
# SP290: AEAD_VERSION_NUMBER is not inlined in any doc -> the multi-line
# truncation is harmless today.  But the header_defines() captures only '\'
# as the value -- if a doc ever inlines the full multi-line value, the gate
# would report a mismatch (false positive).
#
# More important: check-doc-macro-values.py's header_defines() uses
# re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]+)', txt) --
# for AEAD_VERSION_NUMBER the value is '\' (a line continuation).  The
# captured value is '\', which is not the real value.  A doc inlining
# AEAD_VERSION_NUMBER = 0x01020300 would be compared against '\' -> FAIL
# (false positive).
#
# Verify: what is the real AEAD_VERSION_NUMBER value?
import io, re
p = '/mnt/f/AEAD/include/aead/aead_version.h'
txt = io.open(p, encoding='utf-8', errors='replace').read()
i = txt.find('AEAD_VERSION_NUMBER')
print(repr(txt[i-50:i+200]))


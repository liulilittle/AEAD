#!/usr/bin/env python3
# SP324: inspect is_export_grade and its use of suite_status.
import io, os, re
p = '/mnt/f/AEAD/src/modes/aead_tls.c'
s = io.open(p, encoding='utf-8', errors='replace').read()
i = s.find('is_export_grade')
print(s[max(0, i - 100):i + 800])


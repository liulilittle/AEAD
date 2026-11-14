#!/usr/bin/env python3
# SP294: 3 .inc files reference public macros.  Does the gate's all_text()
# scan them?  The suffix list is ('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')
# -- '.inc' is NOT in the list -> the macros used only in .inc files would be
# reported as unused.
# Check: are AEAD_CPU_AVX512BW / AEAD_RC2_RK_WORDS / AEAD_SEED_ROUNDS in the
# gate's 'unused' list?
import subprocess
r = subprocess.run(['python3', '/mnt/f/AEAD/scripts/check-doc-macro-usage.py'],
                   capture_output=True, text=True, timeout=300)
print('rc:', r.returncode)
for line in r.stdout.splitlines():
    if 'AEAD_CPU_AVX512BW' in line or 'AEAD_RC2_RK_WORDS' in line or 'AEAD_SEED_ROUNDS' in line:
        print('  ' + line.strip())
print('--- unused count line ---')
for line in r.stdout.splitlines():
    if 'used nowhere' in line:
        print('  ' + line.strip())


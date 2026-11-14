import hashlib
import io
import re
import subprocess
import sys

ROOT = '/mnt/f/AEAD'
P = 'src/sp4/s390x_cpacf.c'
TREE = 'build-sha-s390x'

orig = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
io.open(ROOT + '/.opencode/backups/s390x_cpacf.c.sp225', 'w',
        encoding='utf-8', newline='').write(orig)
sha0 = hashlib.sha256(orig.encode()).hexdigest()
print('baseline sha256', sha0[:16])


def sh(cmd, timeout=560):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd=ROOT)


# Find the KIMD function-code dispatch: SHA-512 must ask for code 3.
m = re.search(r'[^\n]*KIMD[^\n]*SHA512[^\n]*\n', orig)
print('anchor candidate:', (m.group(0).strip()[:90] if m else 'NONE'))


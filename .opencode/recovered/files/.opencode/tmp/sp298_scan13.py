#!/usr/bin/env python3
# SP298: 6 declarations preceded by blank + #define.  The gate's walk-back:
# - skips the blank line,
# - then sees the #define run and skips it IF the comment is directly above
#   (k >= 0 and lines[k].strip().endswith('*/')).
# But here there is a BLANK line between the comment and the #define, so the
# rule does NOT apply -> the walk stops at the #define -> NOT covered.
# Is that correct?  A #define separated from the comment by a blank line is a
# section boundary (SP271), so the declaration after it is NOT covered by the
# comment.  The gate would report it as uncovered (report only, not FAIL).
# Verify the gate's verdict for these 6.
import subprocess
r = subprocess.run(['python3', '/mnt/f/AEAD/scripts/check-doc-api-comments.py'],
                   capture_output=True, text=True, timeout=300)
print('rc:', r.returncode)
for line in r.stdout.splitlines():
    if 'no header comment' in line or 'undocumented' in line:
        print('  ' + line.strip())
# check the 6 names
for name in ['aead_siv_max_ad', 'aead_gcm_siv_max_bytes', 'aead_backend_poison',
             'aead_ssl3_verify_data_bytes', 'aead_pq_slhdsa_max_seed_bytes',
             'aead_rsa_pss_auto_salt']:
    pass


import re
s = open('/mnt/f/AEAD/src/soft/pq_slhdsa.c').read()
for name in ['slh_sha256','slh_shake256','slh_shake128','slh_sha512','slh_prf','slh_hash','aead_sha','aead_shake','aead_digest','aead_keccak','PRF_msg','H_msg']:
    for m in re.finditer(re.escape(name), s):
        seg = s[max(0,m.start()-50):m.end()+50].replace('\n',' ')
        print(f"{name} @{m.start()}: ...{seg}...")
        break


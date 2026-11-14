import io, re
s = io.open('/mnt/f/AEAD/include/aead/aead_aead.h', encoding='utf-8', newline='').read()
i = s.find('#ifndef AEAD_AEAD_H')
print('guard idx:', i)
print(repr(s[i-80:i+60]))
hmut = re.sub(r'#ifndef AEAD_AEAD_H\n#define AEAD_AEAD_H\n', '', s, count=1)
print('mutated len:', len(hmut), 'orig len:', len(s))


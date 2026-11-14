import io, re
s = io.open('/mnt/f/AEAD/include/aead/aead_aead.h', encoding='utf-8', newline='').read()
hmut = re.sub(r'#ifndef AEAD_AEAD_H\n#define AEAD_AEAD_H\n', '', s, count=1)
print('--- original head ---')
print(s[:400])
print('--- mutated head ---')
print(hmut[:400])
print('--- counts ---')
print('typedef in orig:', s.count('typedef'), 'in mut:', hmut.count('typedef'))
print('struct in orig:', s.count('struct'), 'in mut:', hmut.count('struct'))


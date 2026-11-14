import io, os, re

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-macro-shifts.py')
src = io.open(G, encoding='utf-8').read()

# Print the SHIFT regex and the var_shifts filter as the gate sees them.
i = src.index('SHIFT = re.compile')
print(src[i:i+220])
j = src.index('var_shifts = ')
print(src[j:j+200])


import io, re
p = '/mnt/f/AEAD/src/x86/gcm_vaes512.c'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
# find enclosing function of line 333
start = None
for i in range(332, -1, -1):
    if re.match(r'^(static\s+)?\w[\w\s\*]*\b(aead_\w+|gcm_\w+)\s*\(', lines[i]):
        start = i
        break
print('enclosing function starts at line %d:' % (start + 1))
for i in range(start, min(start + 22, len(lines))):
    print('  %d: %s' % (i + 1, lines[i][:115]))
print()
print('--- how is this function reached? callers:')
src = '\n'.join(lines)
fname = re.match(r'^(?:static\s+)?\w[\w\s\*]*?\b(\w+)\s*\(', lines[start]).group(1)
print('  function name: %s' % fname)
import subprocess


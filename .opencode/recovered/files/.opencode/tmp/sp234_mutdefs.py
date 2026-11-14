import io, os, re
ROOT = '/mnt/f/AEAD'
print('=== digest-mutation.sh md5-s3 definition:')
s = io.open(os.path.join(ROOT, 'scripts/digest-mutation.sh'), encoding='utf-8', errors='replace').read()
lines = s.splitlines()
for i, l in enumerate(lines, 1):
    if 'md5' in l.lower() or 'anchor' in l.lower():
        print('  %d: %s' % (i, l.rstrip()[:120]))
print()
print('=== aead-mutation.sh gcm-fragment-fold definition:')
s2 = io.open(os.path.join(ROOT, 'scripts/aead-mutation.sh'), encoding='utf-8', errors='replace').read()
lines2 = s2.splitlines()
for i, l in enumerate(lines2, 1):
    if 'fragment' in l.lower() or 'anchor' in l.lower():
        print('  %d: %s' % (i, l.rstrip()[:120]))


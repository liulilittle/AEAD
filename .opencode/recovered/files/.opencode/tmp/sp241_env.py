import io, os, re, subprocess

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'build', 'VERIFICATION_BUILD.md')
s = io.open(p, encoding='utf-8', errors='replace').read()
lines = s.splitlines()

# 1. The section-0 environment block claims a specific uname output.
print('=== section 0 (lines 13-40) ===')
print('\n'.join(lines[12:40]))
print()
# 2. The log index (section 9) lists files; check each exists.
print('=== section 9: log index ===')
idx = [ln for ln in lines if ln.startswith('|') or re.match(r'^\s*[-*]\s+`?build/', ln)]
for ln in idx[:20]:
    print('  ' + ln[:120])


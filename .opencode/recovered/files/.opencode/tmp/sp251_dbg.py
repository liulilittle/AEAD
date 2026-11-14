import io, os, re
ROOT = '/mnt/f/AEAD'
txt = io.open(os.path.join(ROOT, 'scripts/build-wsl.sh'), encoding='utf-8').read()
print('literal case "$1" in present:', 'case "$1" in' in txt)
m = re.search(r'case "\$1" in(.*?)\nesac', txt, re.S)
print('regex match:', bool(m))
if m:
    print('body head:', repr(m.group(1)[:80]))
# try a looser pattern
m2 = re.search(r'case\s+"\$1"\s+in(.*?)esac', txt, re.S)
print('looser match:', bool(m2))


import io, os, re
ROOT = '/mnt/f/AEAD'
txt = io.open(os.path.join(ROOT, 'scripts/build-wsl.sh'), encoding='utf-8').read()
m = re.search(r'case\s+"\$1"\s+in(.*?)esac', txt, re.S)
body = m.group(1)
for line in body.split('\n'):
    s = line.strip()
    mm = re.match(r'^([^)]+)\)\s', s)
    if not mm:
        continue
    pat = mm.group(1)
    if pat == '*':
        print('STAR line:', repr(s))
        print('  error: in s =', 'error:' in s)
        print('  usage 1 in s =', 'usage 1' in s)


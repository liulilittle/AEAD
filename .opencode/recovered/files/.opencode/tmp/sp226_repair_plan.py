import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
lines = s.split('\n')
last = lines[-1]
if last.strip() == '':
    last = lines[-2]
prefix = '- SP226：AEAD 侧无 auto=0 盲区'
i = last.index(prefix)
tail = last[i + len(prefix):]
# The clipped SP225 remainder is everything after the SP226 text.
marker = 'build/SP226-AEAD-AUTO-BACKEND-AUDIT.md，D-474。'
j = tail.index(marker) + len(marker)
sp226_text = prefix + tail[:j]
sp225_remainder = tail[j:]
assert sp225_remainder.startswith('——`ppc64le_sha.c`'), sp225_remainder[:40]

sp225_line = '- SP225：`auto=0` 内核零覆盖' + sp225_remainder
out = lines[:-1]
if lines[-1].strip() == '':
    out = lines[:-2]
out.append(sp225_line)
out.append(sp226_text)
if lines[-1].strip() == '':
    out.append('')
io.open(p, 'w', encoding='utf-8', newline='').write('\n'.join(out))
print('repaired')
print('SP225 line starts:', sp225_line[:60])
print('SP226 line starts:', sp226_text[:60])


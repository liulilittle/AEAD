import io

p = '.opencode/plan.md'
lines = io.open(p, encoding='utf-8', newline='').read().split('\n')
if lines[-1].strip() == '':
    lines = lines[:-1]
last = lines[-1]
prefix = '- SP227：独立门禁系统性校核'
i = last.index(prefix)
tail = last[i + len(prefix):]
marker = 'build/SP227-GATE-INTEGRITY-AND-TMP-CLEANUP.md，D-475。'
j = tail.index(marker) + len(marker)
sp227_text = prefix + tail[:j]
sp226_remainder = tail[j:]
assert sp226_remainder.startswith('——探针链各树'), sp226_remainder[:40]
sp226_line = '- SP226：AEAD 侧无 auto=0 盲区' + sp226_remainder
lines[-1] = sp226_line
lines.append(sp227_text)
io.open(p, 'w', encoding='utf-8', newline='').write('\n'.join(lines) + '\n')
print('SP226:', sp226_line[:70])
print('SP227:', sp227_text[:70])


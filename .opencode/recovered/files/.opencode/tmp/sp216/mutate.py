import io

p = 'scripts/perf-floor-gate.sh'
s = io.open(p, encoding='utf-8', newline='').read()
tail = (' Reproduce: scripts/probes/sm4-ctr-floor-probe.c (block kernel, '
        '48-block batches) plus tests/x86/bench_x86 row sm4-ctr at 65536 B.')
if tail not in s:
    print('mutation anchor missing')
    raise SystemExit(1)
io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(tail, '', 1))
print('mutation applied: sm4-ctr reproduce instruction removed')


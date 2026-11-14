import io

p = 'scripts/perf-floor-gate.sh'
s = io.open(p, encoding='utf-8', newline='').read()
old = ("printf 'best measured shipped BLAKE2b digest 1.87 TSC cpb "
       "(docs/performance.md 1 MiB column); floor 1.8500. The older 64 KiB 2.54 "
       "number is load-dependent and is not used as a floor.' ;;")
new = ("printf 'best measured shipped BLAKE2b digest 1.87 TSC cpb "
       "(docs/performance.md 1 MiB column); floor 1.8500. The older 64 KiB 2.54 "
       "number is load-dependent and is not used as a floor. NOTE (SP216): this "
       "floor is an OBSERVATION, not a model, so it carries no design-point "
       "token; if a faster machine lands below it, assert-floor-headroom.py "
       "reports UNSOURCED and the gate fails. That failure is a prompt to "
       "derive a model or to re-measure deliberately -- it is NOT license to "
       "widen the floor (D-411 rule 3). Reproduce: tests/digest/bench_digest "
       "row BLAKE2b at 1048576 B.' ;;")
if old not in s:
    print('blake2b anchor missing')
    raise SystemExit(1)
io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new, 1))
print('blake2b floor note added')


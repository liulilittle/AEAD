import io

p = 'scripts/perf-floor-gate.sh'
s = io.open(p, encoding='utf-8', newline='').read()
old = ("NOTE (SP216): this "
       "floor is an OBSERVATION, not a model, so it carries no design-point "
       "token; if a faster machine lands below it, assert-floor-headroom.py "
       "reports UNSOURCED and the gate fails.")
new = ("NOTE (SP216): this "
       "floor is an OBSERVATION, not a model, so there is no derivation to "
       "audit; if a faster machine lands below it, assert-floor-headroom.py "
       "reports UNSOURCED and the gate fails.")
if old not in s:
    print('anchor missing')
    raise SystemExit(1)
io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new, 1))
print('blake2b note reworded to avoid matching the design-point tokens')


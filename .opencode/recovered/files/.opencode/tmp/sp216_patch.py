import io

GATE = 'scripts/perf-floor-gate.sh'
s = io.open(GATE, encoding='utf-8', newline='').read()

# 1) sm4-ctr: give the design-point floor a reproduce instruction.  Its text
#    already names the probe but never said "Reproduce", which is the token
#    assert-floor-headroom.py requires before it will accept a floor that sits
#    above a measurement as a *declared* design point.
old_tail = ('Using the 1-chain latency (22.29/16=1.39 cpb) would be a different '
            'kernel and would let a 2x regression pass.')
new_tail = ('Using the 1-chain latency (22.29/16=1.39 cpb) would be a different '
            'kernel and would let a 2x regression pass. Reproduce: '
            'scripts/probes/sm4-ctr-floor-probe.c (block kernel, 48-block '
            'batches) plus tests/x86/bench_x86 row sm4-ctr at 65536 B.')
if old_tail not in s:
    print('sm4-ctr anchor missing')
    raise SystemExit(1)
s = s.replace(old_tail, new_tail, 1)

# 2) Producer-side invariant: a floor that claims to be a design point must
#    carry a reproduce instruction, because the consumer will otherwise call it
#    UNSOURCED and fail the gate as soon as the machine measures below it.
anchor = '''    # (b) --primitives all is exactly the canonical list, in order
'''
addition = '''    # (a2) A floor that CLAIMS to be a design point must also say how to
    # reproduce it.  assert-floor-headroom.py only accepts "floor above the
    # measurement" as a declared design point when the source text carries both
    # a design-point token AND a REPRODUCE instruction; otherwise it reports
    # UNSOURCED and the gate fails.  sm4-ctr hit exactly that on a fast run
    # (SP216): the text derived the three-chain model and named the probe but
    # never said "Reproduce", so a measurement 0.67 percent BELOW the floor
    # turned a legitimate design point into a red gate.  Checking the two texts
    # against each other here keeps that from recurring.
    for prim in "${ALL_PRIMITIVES[@]}"; do
        src=$(floor_source_for "$prim" 2>/dev/null) || src=""
        up=$(printf '%s' "$src" | tr 'a-z' 'A-Z')
        case "$up" in
            *"DESIGN POINT"*|*"DESIGN-POINT"*)
                total=$((total + 1))
                case "$up" in
                    *REPRODUCE*)
                        printf '  PASS  reproducible  %-12s design point names a reproducer\\n' "$prim" ;;
                    *)
                        failures=$((failures + 1))
                        printf '  FAIL  reproducible  %-12s design point has no Reproduce instruction\\n' "$prim" ;;
                esac ;;
        esac
    done

'''
if anchor not in s:
    print('selftest anchor missing')
    raise SystemExit(1)
s = s.replace(anchor, addition + anchor, 1)

io.open(GATE, 'w', encoding='utf-8', newline='').write(s)
print('patched sm4-ctr floor source and coverage selftest')


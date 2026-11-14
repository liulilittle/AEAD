import io
import sys

P = 'tests/digest/test_digest_dispatch.c'
s = io.open(P, encoding='utf-8', newline='').read()

# 1) include the shared probe header next to the other local includes
inc_anchor = '#include "../src/core/aead_digest_internal.h"\n'
if inc_anchor not in s:
    print('include anchor missing')
    sys.exit(1)
if '#include "tier_probe.h"' not in s:
    s = s.replace(inc_anchor, inc_anchor + '#include "tier_probe.h"\n', 1)

# 2) replace the inline tier table + ISA switch with the shared lookup
start_tok = '    const char *want = getenv("AEAD_GATE_TIER");\n'
end_tok = '    got = aead_digest_pick_impl(alg);'
i = s.index(start_tok)
j = s.index(end_tok, i)

new_block = '''    const char *want = getenv("AEAD_GATE_TIER");
    aead_tier_expect expect;
    unsigned expect_impl;
    aead_digest_alg alg;
    unsigned got;
    int isa_present;
    int auto_by_contract;
    int probe;

    /* The tier table and the ISA probe live in tier_probe.h so that this gate
     * and the KAT's forced-backend case cannot drift apart. */
    probe = aead_tier_expect_lookup(want, &expect);
    if (probe == 1) {
        printf("gate: no AEAD_GATE_TIER set, nothing to check\\n");
        return;
    }
    if (probe != 0) {
        AEAD_CHECK_MSG(0, "unknown AEAD_GATE_TIER");
        return;
    }
    expect_impl = expect.impl;
    alg = expect.alg;
    isa_present = expect.isa_present;
    auto_by_contract = expect.auto_by_contract;

'''
s = s[:i] + new_block + s[j:]
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('dispatch patched: removed %d chars' % (j - i))


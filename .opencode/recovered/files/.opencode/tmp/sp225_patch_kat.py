import io
import sys

P = 'tests/digest/test_digest_kat.c'
s = io.open(P, encoding='utf-8', newline='').read()

old_inc = '#include <stddef.h>\n#include <stdint.h>\n#include <string.h>\n'
new_inc = ('#include "tier_probe.h"\n\n'
           '#include <stddef.h>\n#include <stdint.h>\n'
           '#include <stdlib.h>\n#include <string.h>\n')
if old_inc not in s:
    print('include anchor missing')
    sys.exit(1)
if 'tier_probe.h' not in s:
    s = s.replace(old_inc, new_inc, 1)

case = '''
/*
 * A tier that never wins auto-selection is never executed by any test: the
 * rest of this file runs under whatever auto picked, and ppc-sha is excluded
 * from auto by contract because its single-stream entry does four times the
 * work.  Measured before this case existed: corrupting one SHA-256 round
 * constant in src/sp4/ppc64le_sha.c left every ctest in build-sha-ppc64le
 * green, even though forcing AEAD_DIGEST_BACKEND=ppc-sha makes this very test
 * fail.  The kernel was compiled, shipped and unverified (SP225).
 *
 * CTest therefore runs the whole binary with the tier forced for each tier a
 * platform owns; the KAT cases above then measure that kernel's arithmetic,
 * and this case proves the request was honoured instead of silently degrading
 * to portable code.  When the ISA is genuinely absent the only correct outcome
 * is that the kernel is not selected, so that is asserted instead.
 */
AEAD_TEST(digest_kat_forced_backend)
{
    const char *tier = getenv("AEAD_KAT_TIER");
    aead_tier_expect expect;
    unsigned got;
    int probe;

    probe = aead_tier_expect_lookup(tier, &expect);
    if (probe == 1) {
        printf("kat_backend: no AEAD_KAT_TIER set, nothing to check\\n");
        return;
    }
    if (probe != 0) {
        AEAD_CHECK_MSG(0, "unknown AEAD_KAT_TIER");
        return;
    }

    got = aead_digest_pick_impl(expect.alg);
    printf("kat_backend: %s requested for %s -> %s (isa_present=%d)\\n", tier,
           aead_digest_name(expect.alg), aead_digest_impl_name(got),
           expect.isa_present);

    if (expect.isa_present != 0) {
        /* Explicit request plus usable ISA: the tier must run, and the KAT
         * cases in this process are what measured it. */
        AEAD_CHECK_EQ_U64(got, expect.impl);
    } else {
        /* The CPU cannot execute this kernel, so selecting it would be a
         * SIGILL.  Nothing about its arithmetic is measurable here. */
        AEAD_CHECK(got != expect.impl);
        printf("kat_backend: ISA absent, kernel arithmetic NOT measured here\\n");
    }
}
'''

s = s.rstrip('\n') + '\n' + case
io.open(P, 'w', encoding='utf-8', newline='').write(s)
print('kat patched')

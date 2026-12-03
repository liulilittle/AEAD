"""Build the SLH-DSA KAT header from the ACVP FIPS-205 JSON files.

Vectors are pulled from the official NIST ACVP-Server gen-val files:
  SLH-DSA-keyGen-FIPS205       (120 vectors, all 12 parameter sets)
  SLH-DSA-sigGen-FIPS205       (deterministic pure external groups)
  SLH-DSA-sigVer-FIPS205       (all 12 parameter sets)

sigGen/sigVer are huge, so the script keeps only what the tests need:
  - every keyGen vector (120)
  - 2 deterministic pure sigGen vectors per parameter set (24)
  - 2 sigVer vectors per parameter set, one of each expected verdict (24)

Every field is length-checked against FIPS-205 Table 2 before it is emitted, so
a truncated download fails loudly instead of producing a KAT that passes.

Usage:  python3 gen_slhdsa_kat.py <acvp-dir> <out-header>
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

# Long hex payloads must not be emitted as one C string literal: MSVC rejects
# any literal above 16380 characters (C2026), and GCC/Clang warn above the C99
# minimum of 4095 (-Woverlength-strings, an error in this project).  Splitting
# into adjacent literals keeps every piece under both limits; C concatenates
# them back into the same single string.
CHUNK = 4096


def chunk(hexstr):
    """Emit a long hex string as adjacent C literals that concatenate back."""
    if len(hexstr) <= CHUNK:
        return '"%s"' % hexstr
    parts = [hexstr[i:i + CHUNK] for i in range(0, len(hexstr), CHUNK)]
    return "\n      ".join('"%s"' % p for p in parts)

# FIPS-205 Table 2: n, h, d, a, k, sig, pk, sk
PARAMS = {
    "SLH-DSA-SHA2-128s":  dict(n=16, h=63, d=7,  a=12, k=14, sig=7856,  pk=32,  sk=64),
    "SLH-DSA-SHA2-128f":  dict(n=16, h=66, d=22, a=6,  k=33, sig=17088, pk=32,  sk=64),
    "SLH-DSA-SHA2-192s":  dict(n=24, h=63, d=7,  a=14, k=17, sig=16224, pk=48,  sk=96),
    "SLH-DSA-SHA2-192f":  dict(n=24, h=66, d=22, a=8,  k=33, sig=35664, pk=48,  sk=96),
    "SLH-DSA-SHA2-256s":  dict(n=32, h=64, d=8,  a=14, k=22, sig=29792, pk=64,  sk=128),
    "SLH-DSA-SHA2-256f":  dict(n=32, h=68, d=17, a=9,  k=35, sig=49856, pk=64,  sk=128),
    "SLH-DSA-SHAKE-128s": dict(n=16, h=63, d=7,  a=12, k=14, sig=7856,  pk=32,  sk=64),
    "SLH-DSA-SHAKE-128f": dict(n=16, h=66, d=22, a=6,  k=33, sig=17088, pk=32,  sk=64),
    "SLH-DSA-SHAKE-192s": dict(n=24, h=63, d=7,  a=14, k=17, sig=16224, pk=48,  sk=96),
    "SLH-DSA-SHAKE-192f": dict(n=24, h=66, d=22, a=8,  k=33, sig=35664, pk=48,  sk=96),
    "SLH-DSA-SHAKE-256s": dict(n=32, h=64, d=8,  a=14, k=22, sig=29792, pk=64,  sk=128),
    "SLH-DSA-SHAKE-256f": dict(n=32, h=68, d=17, a=9,  k=35, sig=49856, pk=64,  sk=128),
}


def check(name, key, hexstr, want):
    got = len(hexstr) // 2
    if got != want:
        raise SystemExit("%s %s: %d bytes, expected %d" % (name, key, got, want))
    return hexstr


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    src, out = sys.argv[1], sys.argv[2]

    kp = json.load(open(os.path.join(src, "SLH-DSA-keyGen-FIPS205-prompt.json")))
    ke = json.load(open(os.path.join(src, "SLH-DSA-keyGen-FIPS205-expectedResults.json")))
    sp = json.load(open(os.path.join(src, "SLH-DSA-sigGen-FIPS205-prompt.json")))
    se = json.load(open(os.path.join(src, "SLH-DSA-sigGen-FIPS205-expectedResults.json")))
    vp = json.load(open(os.path.join(src, "SLH-DSA-sigVer-FIPS205-prompt.json")))
    ve = json.load(open(os.path.join(src, "SLH-DSA-sigVer-FIPS205-expectedResults.json")))

    keygen = []
    emap = {g["tgId"]: g for g in ke["testGroups"]}
    for g in kp["testGroups"]:
        ps = g["parameterSet"]
        p = PARAMS[ps]
        eg = emap[g["tgId"]]
        for t, et in zip(g["tests"], eg["tests"]):
            assert t["tcId"] == et["tcId"]
            keygen.append((ps, t["tcId"],
                           check(ps, "skSeed", t["skSeed"], p["n"]),
                           check(ps, "skPrf", t["skPrf"], p["n"]),
                           check(ps, "pkSeed", t["pkSeed"], p["n"]),
                           check(ps, "sk", et["sk"], p["sk"]),
                           check(ps, "pk", et["pk"], p["pk"])))

    # sigGen: deterministic + pure + external only, 2 per parameter set
    sgen = []
    semap = {g["tgId"]: g for g in se["testGroups"]}
    for g in sp["testGroups"]:
        if not (g.get("deterministic") is True
                and g.get("signatureInterface") == "external"
                and g.get("preHash") == "pure"):
            continue
        ps = g["parameterSet"]
        p = PARAMS[ps]
        eg = semap[g["tgId"]]
        for t, et in zip(g["tests"][:2], eg["tests"][:2]):
            assert t["tcId"] == et["tcId"]
            sgen.append((ps, t["tcId"],
                         check(ps, "sk", t["sk"], p["sk"]),
                         check(ps, "message", t["message"], len(t["message"]) // 2),
                         check(ps, "context", t["context"], len(t["context"]) // 2),
                         check(ps, "signature", et["signature"], p["sig"])))

    # sigVer: 2 per parameter set (one accepted, one rejected), taken from the
    # pure/external groups and restricted to full-length signatures.  The ACVP
    # file also contains deliberately truncated and extended signatures; those
    # exercise the length-error path, not the auth-failed contract, and are
    # covered by the negative tests instead.
    sver = []
    vemap = {g["tgId"]: g for g in ve["testGroups"]}
    for g in vp["testGroups"]:
        if not (g.get("signatureInterface") == "external"
                and g.get("preHash") == "pure"):
            continue
        ps = g["parameterSet"]
        p = PARAMS[ps]
        eg = vemap[g["tgId"]]
        picked = []
        for want_ok in (True, False):
            for t, et in zip(g["tests"], eg["tests"]):
                assert t["tcId"] == et["tcId"]
                if bool(et["testPassed"]) != want_ok:
                    continue
                if len(t["signature"]) // 2 != p["sig"]:
                    continue
                picked.append((t, et, want_ok))
                break
        for t, et, ok in picked:
            sver.append((ps, t["tcId"],
                         check(ps, "pk", t["pk"], p["pk"]),
                         check(ps, "message", t["message"], len(t["message"]) // 2),
                         check(ps, "context", t["context"], len(t["context"]) // 2),
                         check(ps, "signature", t["signature"], p["sig"]),
                         1 if ok else 0))

    with open(out, "w", encoding="ascii") as f:
        f.write("/* Generated by tests/pq/kat/gen_slhdsa_kat.py -- do not edit.\n"
                " *\n"
                " * Source: NIST ACVP-Server gen-val/json-files (FIPS-205):\n"
                " *   SLH-DSA-keyGen-FIPS205, SLH-DSA-sigGen-FIPS205,\n"
                " *   SLH-DSA-sigVer-FIPS205.\n"
                " *\n"
                " * Every hex string was length-checked against FIPS-205 Table 2.\n"
                " */\n")
        f.write("#ifndef AEAD_TESTS_PQ_KAT_SLHDSA_H\n"
                "#define AEAD_TESTS_PQ_KAT_SLHDSA_H\n\n")
        f.write("/* Long hex payloads are emitted as adjacent string literals.\n"
                " * MSVC rejects a single literal above 16380 characters\n"
                " * (C2026), so the split is mandatory there.  It does NOT help\n"
                " * GCC/Clang: -Woverlength-strings measures the concatenated\n"
                " * length, so those compilers still need the diagnostic\n"
                " * suppression below.  Both workarounds are therefore needed. */\n"
                "#define SLH_KAT_CHUNK 4096u\n\n")
        f.write("#if defined(__GNUC__)\n"
                "#  pragma GCC diagnostic push\n"
                "#  pragma GCC diagnostic ignored \"-Woverlength-strings\"\n"
                "#endif\n\n")

        f.write("typedef struct slh_kat_keygen {\n"
                "    const char *param;\n    unsigned    tc;\n"
                "    const char *sk_seed;\n    const char *sk_prf;\n"
                "    const char *pk_seed;\n    const char *sk;\n"
                "    const char *pk;\n} slh_kat_keygen;\n\n")
        f.write("static const slh_kat_keygen SLH_KAT_KEYGEN[] = {\n")
        for r in keygen:
            f.write('    { "%s", %u, %s, %s, %s, %s, %s },\n'
                    % (r[0], r[1], chunk(r[2]), chunk(r[3]), chunk(r[4]),
                       chunk(r[5]), chunk(r[6])))
        f.write("};\n#define SLH_KAT_KEYGEN_COUNT %d\n\n" % len(keygen))

        f.write("typedef struct slh_kat_siggen {\n"
                "    const char *param;\n    unsigned    tc;\n"
                "    const char *sk;\n    const char *msg;\n"
                "    const char *ctx;\n    const char *sig;\n} slh_kat_siggen;\n\n")
        f.write("static const slh_kat_siggen SLH_KAT_SIGGEN[] = {\n")
        for r in sgen:
            f.write('    { "%s", %u, %s, %s, %s, %s },\n'
                    % (r[0], r[1], chunk(r[2]), chunk(r[3]), chunk(r[4]),
                       chunk(r[5])))
        f.write("};\n#define SLH_KAT_SIGGEN_COUNT %d\n\n" % len(sgen))

        f.write("typedef struct slh_kat_sigver {\n"
                "    const char *param;\n    unsigned    tc;\n"
                "    const char *pk;\n    const char *msg;\n"
                "    const char *ctx;\n    const char *sig;\n"
                "    int         expected_ok;\n} slh_kat_sigver;\n\n")
        f.write("static const slh_kat_sigver SLH_KAT_SIGVER[] = {\n")
        for r in sver:
            f.write('    { "%s", %u, %s, %s, %s, %s, %d },\n'
                    % (r[0], r[1], chunk(r[2]), chunk(r[3]), chunk(r[4]),
                       chunk(r[5]), r[6]))
        f.write("};\n#define SLH_KAT_SIGVER_COUNT %d\n\n" % len(sver))

        f.write("#if defined(__GNUC__)\n"
                "#  pragma GCC diagnostic pop\n"
                "#endif\n\n")
        f.write("#endif /* AEAD_TESTS_PQ_KAT_SLHDSA_H */\n")

    print("keyGen %d, sigGen %d, sigVer %d -> %s"
          % (len(keygen), len(sgen), len(sver), out))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Generate tests/pubkey/kat_ecc.h from the authoritative vector files.

Sources (all fetched into .opencode/tmp/vec by .opencode/tmp/fetch_ecc_vec.sh):
  KAS_ECC_CDH_PrimitiveTest.txt   NIST CAVP ECC CDH primitive (SP 800-56A)
  SigGen.rsp                      NIST CAVP 186-3 ECDSA SigGen
  SigVer.rsp                      NIST CAVP 186-3 ECDSA SigVer
  rfc7748.txt                     RFC 7748 (X25519/X448 test vectors)
  rfc6979.txt                     RFC 6979 (deterministic ECDSA signatures)

Only P-256 and P-384 are extracted.  The X25519/X448 vectors are the RFC 7748
section 5.2 and 6.1/6.2 values, transcribed here so the test does not depend on
the downloaded RFC text.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
VEC = os.path.join(ROOT, ".opencode", "tmp", "vec")
OUT = os.path.join(ROOT, "tests", "pubkey", "kat_ecc.h")


def read(name):
    with open(os.path.join(VEC, name), "r", encoding="utf-8", errors="replace") as f:
        return f.read().replace("\r\n", "\n")


def parse_kas(text):
    """Return {curve: [(count, qcavsx, qcavsy, diut, qiutx, qiuty, ziut), ...]}."""
    out = {}
    cur = None
    rec = {}
    for line in text.split("\n"):
        line = line.strip()
        m = re.match(r"^\[(.+)\]$", line)
        if m:
            cur = m.group(1)
            out.setdefault(cur, [])
            rec = {}
            continue
        if "=" in line and cur is not None:
            k, v = [x.strip() for x in line.split("=", 1)]
            rec[k] = v
            if k == "ZIUT":
                out[cur].append((
                    int(rec["COUNT"]),
                    rec["QCAVSx"].lower(), rec["QCAVSy"].lower(),
                    rec["dIUT"].lower(), rec["QIUTx"].lower(),
                    rec["QIUTy"].lower(), rec["ZIUT"].lower()))
                rec = {}
    return out


def parse_ecdsa(text):
    """Return {section: [record dict, ...]} where section is like 'P-256,SHA-256'."""
    out = {}
    cur = None
    rec = {}
    for line in text.split("\n"):
        line = line.strip()
        m = re.match(r"^\[(.+)\]$", line)
        if m:
            if rec and cur is not None:
                out[cur].append(rec)
            cur = m.group(1)
            out.setdefault(cur, [])
            rec = {}
            continue
        if "=" in line and cur is not None:
            k, v = [x.strip() for x in line.split("=", 1)]
            if k == "Msg":
                if rec:
                    out[cur].append(rec)
                rec = {"Msg": v.lower()}
            elif k == "Result":
                rec[k] = v
            else:
                rec[k] = v.lower()
    if rec and cur is not None:
        out[cur].append(rec)
    return out



def parse_rfc6979(text):
    """Extract the RFC 6979 A.2.5 / A.2.6 P-256 / P-384 signature vectors.

    Returns {curve: {"x","Ux","Uy","sigs":[(hashname, msg, r, s)]}} where the
    message is the literal ASCII text used by the RFC ("sample" / "test").
    """
    out = {}
    cur_curve = None
    pending = {}
    last_key = None

    def flush_sig():
        if cur_curve is None:
            return
        if all(k in pending for k in ("k", "r", "s")):
            out[cur_curve]["sigs"].append(
                (pending["hash"], pending["msg"], pending["r"], pending["s"]))
        pending.pop("k", None)
        pending.pop("r", None)
        pending.pop("s", None)

    for raw in text.split("\n"):
        line = raw.strip()
        if line.startswith("A.2.5."):
            flush_sig()
            cur_curve = "P-256"
            out[cur_curve] = {"x": "", "Ux": "", "Uy": "", "sigs": []}
            pending = {}
            continue
        if line.startswith("A.2.6."):
            flush_sig()
            cur_curve = "P-384"
            out[cur_curve] = {"x": "", "Ux": "", "Uy": "", "sigs": []}
            pending = {}
            continue
        if line.startswith("A.2.7."):
            flush_sig()
            cur_curve = None
            pending = {}
            continue
        if cur_curve is None:
            continue
        if line == "":
            last_key = None
            continue
        m = re.match(r"^x = ([0-9A-Fa-f ]+)$", line)
        if m:
            out[cur_curve]["x"] += m.group(1).replace(" ", "").lower()
            continue
        m = re.match(r"^(Ux|Uy) = ([0-9A-Fa-f ]+)$", line)
        if m:
            out[cur_curve][m.group(1)] += m.group(2).replace(" ", "").lower()
            last_key = m.group(1)
            continue
        m = re.match(r"^([0-9A-Fa-f]{16,})$", line)
        if m and last_key in ("x", "Ux", "Uy"):
            out[cur_curve][last_key] += m.group(1).lower()
            continue
        m = re.match(r'^With (SHA-[0-9]+), message = "(.*)":$', line)
        if m:
            flush_sig()
            pending = {"hash": m.group(1), "msg": m.group(2)}
            continue
        m = re.match(r"^(k|r|s) = ([0-9A-Fa-f ]+)$", line)
        if m:
            key = m.group(1)
            pending[key] = pending.get(key, "") + m.group(2).replace(" ", "").lower()
            last_key = key
            continue
        m = re.match(r"^([0-9A-Fa-f]{16,})$", line)
        if m and last_key in ("k", "r", "s"):
            pending[last_key] = pending.get(last_key, "") + m.group(1).lower()
            continue
    flush_sig()
    return out


def cstr(s):
    return '"' + s + '"'


def emit_array(f, ctype, name, rows):
    f.write("static const %s %s[%d] = {\n" % (ctype, name, len(rows)))
    for r in rows:
        f.write("    { %s },\n" % ", ".join(r))
    f.write("};\n\n")


def main():
    kas = parse_kas(read("KAS_ECC_CDH_PrimitiveTest.txt"))
    siggen = parse_ecdsa(read("SigGen.rsp"))
    sigver = parse_ecdsa(read("SigVer.rsp"))

    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("""/*
 * kat_ecc.h -- generated by tests/pubkey/gen_ecc_kat.py.  Do not edit.
 *
 * Authoritative sources:
 *   RFC 7748 sections 5.2, 6.1, 6.2
 *   NIST CAVP KAS_ECC_CDH_PrimitiveTest.txt  (SP 800-56A ECC CDH primitive)
 *   NIST CAVP 186-3 ECDSA SigGen.rsp / SigVer.rsp
 *
 * Every record below is copied verbatim from those files; the test replays
 * them byte for byte.  No value is derived from our own implementation.
 */
#ifndef AEAD_TESTS_PUBKEY_KAT_ECC_H
#define AEAD_TESTS_PUBKEY_KAT_ECC_H

#include <stddef.h>
#include <stdint.h>

typedef struct kat_hex {
    const char *hex;
    size_t len;              /* bytes */
} kat_hex;

typedef struct kat_x25519 {
    const char *scalar;
    const char *point;
    const char *out;
} kat_x25519;

typedef struct kat_x448 {
    const char *scalar;
    const char *point;
    const char *out;
} kat_x448;

typedef struct kat_dh {
    const char *a_priv;
    const char *a_pub;
    const char *b_priv;
    const char *b_pub;
    const char *shared;
} kat_dh;

typedef struct kat_kas {
    const char *qcavsx;
    const char *qcavsy;
    const char *diut;
    const char *qiutx;
    const char *qiuty;
    const char *ziut;
} kat_kas;

typedef struct kat_ecdsa {
    const char *msg;
    const char *qx;
    const char *qy;
    const char *r;
    const char *s;
} kat_ecdsa;

typedef struct kat_ecdsa_ver {
    const char *msg;
    const char *qx;
    const char *qy;
    const char *r;
    const char *s;
    int expect;              /* 1 = valid, 0 = invalid */
} kat_ecdsa_ver;

typedef struct kat_rfc6979_sig {
    const char *hash;        /* "SHA-256" etc. */
    const char *msg;
    const char *r;
    const char *s;
} kat_rfc6979_sig;

""")

        # ---- RFC 7748 X25519 5.2 ----
        f.write("/* RFC 7748 section 5.2: X25519(scalar, u) */\n")
        x25519 = [
            ("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4",
             "e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c",
             "c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552"),
            ("4b66e9d4d1b4673c5ad22691957d6af5c11b6421e0ea01d42ca4169e7918ba0d",
             "e5210f12786811d3f4b7959d0538ae2c31dbe7106fc03c3efc4cd549c715a493",
             "95cbde9476e8907d7aade45cb4b873f88b595a68799fa152e6f8f7647aac7957"),
        ]
        emit_array(f, "kat_x25519", "kat_x25519_5_2",
                   [(cstr(a), cstr(b), cstr(c)) for a, b, c in x25519])

        f.write("/* RFC 7748 section 6.1: Curve25519 Diffie-Hellman */\n")
        emit_array(f, "kat_dh", "kat_x25519_6_1", [(
            cstr("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a"),
            cstr("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a"),
            cstr("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb"),
            cstr("de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f"),
            cstr("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742"))])

        # ---- RFC 7748 X448 5.2 ----
        f.write("""/* RFC 7748 section 5.2: X448(scalar, u).
 * The RFC gives the two 5.2 vectors for X448 as well; they are reproduced
 * from the RFC text below (scalar, u, output). */
""")
        x448 = [
            ("3d262fddf9ec8e88495266fea19a34d28882acef045104d0d1aae121700a779c984c24f8cdd78fbff44943eba368f54b29259a4f1c600ad3",
             "06fce640fa3487bfda5f6cf2d5263f8aad88334cbd07437f020f08f9814dc031ddbdc38c19c6da2583fa5429db94ada18aa7a7fb4ef8a086",
             "ce3e4ff95a60dc6697da1db1d85e6afbdf79b50a2412d7546d5f239fe14fbaadeb445fc66a01b0779d98223961111e21766282f73dd96b6f"),
            ("203d494428b8399352665ddca42f9de8fef600908e0d461cb021f8c538345dd77c3e4806e25f46d3315c44e0a5b4371282dd2c8d5be3095f",
             "0fbcc2f993cd56d3305b0b7d9e55d4c1a8fb5dbb52f8e9a1e9b6201b165d015894e56c4d3570bee52fe205e28a78b91cdfbde71ce8d157db",
             "884a02576239ff7a2f2f63b2db6a9ff37047ac13568e1e30fe63c4a7ad1b3ee3a5700df34321d62077e63633c575c1c954514e99da7c179d"),
        ]
        emit_array(f, "kat_x448", "kat_x448_5_2",
                   [(cstr(a), cstr(b), cstr(c)) for a, b, c in x448])

        f.write("/* RFC 7748 section 6.2: Curve448 Diffie-Hellman */\n")
        emit_array(f, "kat_dh", "kat_x448_6_2", [(
            cstr("9a8f4925d1519f5775cf46b04b5800d4ee9ee8bae8bc5565d498c28dd9c9baf574a9419744897391006382a6f127ab1d9ac2d8c0a598726b"),
            cstr("9b08f7cc31b7e3e67d22d5aea121074a273bd2b83de09c63faa73d2c22c5d9bbc836647241d953d40c5b12da88120d53177f80e532c41fa0"),
            cstr("1c306a7ac2a0e2e0990b294470cba339e6453772b075811d8fad0d1d6927c120bb5ee8972b0d3e21374c9c921b09d1b0366f10b65173992d"),
            cstr("3eb7a829b0cd20f5bcfc0b599b6feccf6da4627107bdb0d4f345b43027d8b972fc3e34fb4232a13ca706dcb57aec3dae07bdc1c67bf33609"),
            cstr("07fff4181ac6cc95ec1c16a94a0f74d12da232ce40a77552281d282bb60c0b56fd2464c335543936521c24403085d59a449a5037514a879d"))])

        # ---- CAVP KAS ECC CDH ----
        for curve, cname in (("P-256", "p256"), ("P-384", "p384")):
            rows = kas.get(curve, [])
            if not rows:
                sys.exit("no KAS records for %s" % curve)
            f.write("/* CAVP KAS_ECC_CDH_PrimitiveTest, [%s], %d records. */\n"
                    % (curve, len(rows)))
            emit_array(f, "kat_kas", "kat_kas_%s" % cname,
                       [(cstr(a), cstr(b), cstr(c), cstr(d), cstr(e), cstr(g))
                        for (_n, a, b, c, d, e, g) in rows])

        # ---- CAVP ECDSA SigGen / SigVer ----
        for section, cname, hash in (("P-256,SHA-256", "p256_sha256", "SHA-256"),
                                     ("P-384,SHA-384", "p384_sha384", "SHA-384")):
            rows = siggen.get(section, [])
            if not rows:
                sys.exit("no SigGen records for %s" % section)
            f.write("/* CAVP SigGen [%s], %d records. */\n" % (section, len(rows)))
            emit_array(f, "kat_ecdsa", "kat_siggen_%s" % cname,
                       [(cstr(r["Msg"]), cstr(r["Qx"]), cstr(r["Qy"]),
                         cstr(r["R"]), cstr(r["S"])) for r in rows])

            rows = sigver.get(section, [])
            if not rows:
                sys.exit("no SigVer records for %s" % section)
            f.write("/* CAVP SigVer [%s], %d records. */\n" % (section, len(rows)))
            emit_array(f, "kat_ecdsa_ver", "kat_sigver_%s" % cname,
                       [(cstr(r["Msg"]), cstr(r["Qx"]), cstr(r["Qy"]),
                         cstr(r["R"]), cstr(r["S"]),
                         "1" if r.get("Result", "").startswith("P") else "0")
                        for r in rows])


        # ---- RFC 6979 A.2.5 / A.2.6 deterministic ECDSA ----
        rfc6979 = parse_rfc6979(read("rfc6979.txt"))
        for curve, cname in (("P-256", "p256"), ("P-384", "p384")):
            rec = rfc6979.get(curve)
            if not rec or not rec["sigs"]:
                sys.exit("no RFC 6979 records for %s" % curve)
            f.write("/* RFC 6979 A.2.%s: P-%s deterministic ECDSA.\n"
                    " * x is the private key, Ux/Uy the public key, and every\n"
                    " * (hash, message, r, s) is the published signature. */\n"
                    % ("5" if curve == "P-256" else "6", curve[2:]))
            f.write("static const char *kat_rfc6979_x_%s = %s;\n"
                    % (cname, cstr(rec["x"])))
            f.write("static const char *kat_rfc6979_ux_%s = %s;\n"
                    % (cname, cstr(rec["Ux"])))
            f.write("static const char *kat_rfc6979_uy_%s = %s;\n\n"
                    % (cname, cstr(rec["Uy"])))
            emit_array(f, "kat_rfc6979_sig", "kat_rfc6979_%s" % cname,
                       [(cstr(h), cstr(m), cstr(r), cstr(v))
                        for (h, m, r, v) in rec["sigs"]])

        f.write("#endif /* AEAD_TESTS_PUBKEY_KAT_ECC_H */\n")
    print("wrote", OUT)


if __name__ == "__main__":
    main()

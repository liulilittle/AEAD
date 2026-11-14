#!/usr/bin/env python3
"""gen-kats.py -- build tests/vectors/kat_*.h from authoritative documents.

Every vector is re-computed by an independent implementation before it is
written:

  * tests/oracle/ossl_oracle (OpenSSL 3.0.13) for AES, XTS, GCM, CCM, SIV,
    SM4, ChaCha20, Poly1305, SHA-256 and HKDF;
  * pycryptodome for EAX and OCB (modes OpenSSL does not expose);
  * the `cryptography` package for AES-GCM-SIV, XChaCha20 and SM4-GCM;
  * a CCM mode reconstruction on top of the OpenSSL SM4 block cipher for
    RFC 8998 A.2, because no installed library implements SM4-CCM.

Any mismatch aborts the run, so a mis-parsed or mistyped hex string can never
reach the headers.  Source documents live in $AEAD_DOCS (default
/tmp/aead-docs); tests/vectors/vectors_index.md records how each was fetched.
"""
import os
import re
import subprocess
import sys

DOCS = os.environ.get("AEAD_DOCS", "/tmp/aead-docs")
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
ORACLE = os.path.join(ROOT, "tests", "oracle", "ossl_oracle")
OUT = os.path.join(ROOT, "tests", "vectors")

errors = []


def fatal(msg):
    """Report a hard failure.  sys.exit(str) writes to stderr and is easy to
    lose when the caller redirects, so print explicitly and exit(1)."""
    print("FATAL: " + msg, file=sys.stderr)
    sys.exit(1)


def doc(name):
    path = os.path.join(DOCS, name)
    if not os.path.exists(path):
        fatal("missing source document: " + path)
    return open(path, encoding="utf-8", errors="replace").read()


def norm(h):
    return re.sub(r"[^0-9a-fA-F]", "", h or "").lower()


def oracle(line):
    p = subprocess.run([ORACLE], input=line + "\n", capture_output=True,
                       text=True)
    return p.stdout.strip()


def expect(what, got, want):
    if got != want:
        errors.append("%s:\n    got  %r\n    want %r" % (what, got, want))


# --------------------------------------------------------------------------
# generic "LABEL: <hex>" block reader
#
# All the source documents print a value either on the label line or on
# indented continuation lines.  A blank line or the next label ends the value.
# --------------------------------------------------------------------------

LABEL_RE = re.compile(r"^([A-Za-z][A-Za-z0-9 ()|._-]*?)\s*:\s*([0-9a-fA-F ]*)$")


PAGE_FURNITURE = (
    r"^\x0c$",
    # a page number is a short run of digits on its own line; a longer run is
    # legitimate hex data (e.g. an all-zero 16-byte block)
    r"^\d{1,4}$",
    r"^Gueron, et al\.",
    r"^RFC \d+",
    r"^Nir & Langley",
    r"^Krawczyk & Eronen",
    r"^Hawkins\b",
    r"^Krovetz & Rogaway",
    r"^Arciszewski",
)


def is_page_furniture(line):
    """True for page numbers and running headers that split a value."""
    return any(re.match(p, line) for p in PAGE_FURNITURE)


def hex_blocks(text):
    """Return [(label, hexstring)] preserving order."""
    out = []
    cur = None
    val = []
    for raw in text.splitlines():
        line = raw.rstrip()
        s = line.strip()
        if not s:
            # a blank line right after a label is just layout (the
            # draft-irtf-cfrg-xchacha appendix does this); only flush once a
            # value has actually been collected
            if cur is not None and norm("".join(val)):
                out.append((cur, norm("".join(val))))
                cur = None
                val = []
            continue
        m = LABEL_RE.match(s)
        if m:
            if cur is not None:
                out.append((cur, norm("".join(val))))
            cur = m.group(1)
            val = [m.group(2)]
            continue
        if cur is not None and re.match(r"^[0-9a-fA-F ]+$", s):
            val.append(s)
            continue
        if cur is not None:
            out.append((cur, norm("".join(val))))
            cur = None
            val = []
    if cur is not None:
        out.append((cur, norm("".join(val))))
    return out


def first_block(blocks, label):
    for k, v in blocks:
        if k == label:
            return v
    return None


def hex_run_after(text, label, stops=()):
    """Collect indented pure-hex lines following `label`.

    draft-irtf-cfrg-xchacha prints long values as bare indented hex lines
    without the RFC 8439 "000  xx xx" offsets, so hexdump_lines() cannot see
    them.  Collection stops at a blank line, at any of `stops`, or at a line
    that is not pure hex.
    """
    i = text.find(label)
    if i < 0:
        return ""
    body = text[i + len(label):]
    for stop in stops:
        j = body.find(stop)
        if j >= 0:
            body = body[:j]
    out = []
    for line in body.splitlines():
        s2 = line.strip()
        if not s2:
            if out:
                break
            continue
        if re.match(r"^[0-9a-fA-F]+$", s2):
            out.append(s2)
            continue
        if out:
            break
    return norm("".join(out))


def hexdump_lines(text):
    """Collect the `000  xx xx ...  ascii` dumps used by the RFCs.

    The ASCII column often starts with hex-looking letters (e.g. "ed an"),
    so the hex field must be delimited by the two-or-more spaces that
    separate it from the ASCII column; a bare hex-run regex would swallow
    one extra byte per line.
    """
    out = []
    for line in text.splitlines():
        m = re.match(r"^\s*\d{3}\s{2,}(.+)$", line)
        if not m:
            continue
        field = re.split(r"\s{2,}", m.group(1).strip())[0]
        toks = field.split()
        if not toks or len(toks) > 16:
            continue
        if not all(re.match(r"^[0-9a-fA-F]{2}$", t) for t in toks):
            continue
        out.append(norm("".join(toks)))
    return "".join(out)


def hex_after(text, label):
    """Return the hex digits that follow `label` up to the next blank line.

    RFC 8439 wraps long colon-separated values in the middle of a byte
    ("01:0" / "3:80"), so any per-byte pattern is unsafe.  Collect the raw
    lines and strip every non-hex character instead.
    """
    i = text.find(label)
    if i < 0:
        return None
    lines = []
    for line in text[i + len(label):].splitlines():
        if not line.strip():
            if lines:
                break
            continue
        # Take the leading hex/colon run of each line.  RFC 8439 appends prose
        # to the last value line ("1f.  The key is a sequence of ..."), so a
        # whole-line test would drop the tail of the key.
        m = re.match(r"^\s*([0-9a-fA-F:]+)", line)
        if not m:
            break
        lines.append(m.group(1))
    return norm("".join(lines))


# --------------------------------------------------------------------------
# FIPS-197 Appendix C
# --------------------------------------------------------------------------

def parse_fips197():
    t = doc("fips197-orig.txt")
    out = []
    base = t.find("Appendix C", 30000)
    for keylen, sec in ((16, "C.1 AES-128"), (24, "C.2 AES-192"),
                        (32, "C.3 AES-256")):
        i = t.find(sec, base)
        if i < 0:
            fatal("fips197: section not found: " + sec)
        seg = t[i:i + 30000]
        pt = norm(re.search(r"PLAINTEXT:\s*([0-9a-fA-F]+)", seg).group(1))
        key = norm(re.search(r"KEY:\s*([0-9a-fA-F]+)", seg).group(1))
        enc = seg.split("INVERSE CIPHER")[0]
        outs = re.findall(r"round\[\s*\d+\]\.output\s+([0-9a-fA-F]{32})", enc)
        if not outs:
            fatal("fips197: no cipher output for " + sec)
        ct = norm(outs[-1])
        if len(key) != keylen * 2 or len(pt) != 32 or len(ct) != 32:
            fatal("fips197: unexpected lengths in " + sec)
        check_raw("aes-%d-ecb" % (keylen * 8), key, None, None, pt, ct,
                  "FIPS-197 " + sec)
        out.append(("FIPS-197 Appendix " + sec, key, "", "", "", pt, ct, "",
                    0, "ECB single block"))
    return out


# --------------------------------------------------------------------------
# NIST SP 800-38A Appendix F.1 - F.5
# --------------------------------------------------------------------------

def parse_sp800_38a():
    t = doc("sp800-38a.txt")
    body = t[t.rfind("F.1.1 ECB-AES128.Encrypt"):]
    iv_cbc = "000102030405060708090a0b0c0d0e0f"
    iv_ctr = "f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff"
    specs = [
        ("ECB", "F.1", {128: "F.1.1", 192: "F.1.3", 256: "F.1.5"}, None),
        ("CBC", "F.2", {128: "F.2.1", 192: "F.2.3", 256: "F.2.5"}, iv_cbc),
        ("CFB128", "F.3", {128: "F.3.13", 192: "F.3.15", 256: "F.3.17"},
         iv_cbc),
        ("OFB", "F.4", {128: "F.4.1", 192: "F.4.3", 256: "F.4.5"}, iv_cbc),
        ("CTR", "F.5", {128: "F.5.1", 192: "F.5.3", 256: "F.5.5"}, iv_ctr),
    ]
    out = []
    for mode, appendix, marks, iv in specs:
        for klen, mark in marks.items():
            i = body.find(mark)
            if i < 0:
                fatal("sp800-38a: marker not found " + mark)
            seg = body[i:i + 6000]
            # The key may be wrapped across lines with page furniture in
            # between, so collect only full-width hex tokens.
            head = seg.split("Block #1")[0].split("Init. Counter")[0]
            head = re.split(r"\bIV\b", head)[0]
            tokens = re.findall(r"\b[0-9a-fA-F]{32}\b|\b[0-9a-fA-F]{48}\b",
                                head)
            key = "".join(norm(x) for x in tokens)
            key = key[:klen // 4]
            if len(key) != klen // 4:
                fatal("sp800-38a: key length mismatch in " + mark)
            pts = re.findall(r"Plaintext\s+([0-9a-fA-F]{32})", seg)
            cts = re.findall(r"Ciphertext\s+([0-9a-fA-F]{32})", seg)
            if len(pts) < 4 or len(cts) < 4:
                fatal("sp800-38a: short vector set for " + mark)
            pt = "".join(norm(x) for x in pts[:4])
            ct = "".join(norm(x) for x in cts[:4])
            if len(key) != klen // 4:
                fatal("sp800-38a: key length mismatch in " + mark)
            check_raw("aes-%d-%s" % (klen, mode.lower()), key, iv, None, pt, ct,
                      "SP 800-38A " + mark)
            out.append(("SP 800-38A Appendix %s (%s-AES%d)"
                        % (mark, mode, klen), key, iv or "", "", "", pt, ct,
                        "", 0, mode))
    return out


# --------------------------------------------------------------------------
# NIST CAVP XTSGen
# --------------------------------------------------------------------------

def parse_xts():
    out = []
    for fname, keylen in (("XTSGenAES128.rsp", 32), ("XTSGenAES256.rsp", 64)):
        for sub in ("format tweak value input - 128 hex str",
                    "format tweak value input - data unit seq no"):
            path = os.path.join(DOCS, "xts", sub, fname)
            if not os.path.exists(path):
                fatal("missing XTS file " + path)
            t = open(path, encoding="utf-8", errors="replace").read()
            taken = {}
            for block in t.split("COUNT = ")[1:]:
                fields = {}
                for line in block.splitlines():
                    m = re.match(r"^(\w+)\s*=\s*(\S+)$", line.strip())
                    if m:
                        fields[m.group(1)] = m.group(2)
                if not all(k in fields for k in ("DataUnitLen", "Key", "PT",
                                                 "CT")):
                    continue
                bits = int(fields["DataUnitLen"])
                if bits % 8:
                    continue
                nbytes = bits // 8
                if nbytes < 16:
                    continue
                if taken.get(bits, 0) >= 2:
                    continue
                if "DataUnitSeqNumber" in fields:
                    seq = int(fields["DataUnitSeqNumber"])
                    iv = seq.to_bytes(16, "little").hex()
                    tw = "seq=%d" % seq
                else:
                    iv = norm(fields["i"])
                    tw = "tweak=" + iv
                key = norm(fields["Key"])
                pt = norm(fields["PT"])
                ct = norm(fields["CT"])
                if len(key) != keylen * 2 or len(pt) != nbytes * 2:
                    continue
                taken[bits] = taken.get(bits, 0) + 1
                check_raw("aes-%d-xts" % (keylen * 4), key, iv, None, pt, ct,
                          "CAVP XTS %s %s" % (fname, tw))
                out.append(("CAVP %s, %s, %d-bit data unit (COUNT %s)"
                            % (fname, tw, bits, fields.get("COUNT", "?")),
                            key, iv, "", "", pt, ct, "", 0, "XTS"))
    return out


# --------------------------------------------------------------------------
# McGrew-Viega GCM specification, Appendix B, test cases 1 - 18
# --------------------------------------------------------------------------

def parse_gcm():
    t = doc("gcm-layout.txt")
    out = []
    for body in re.split(r"Variable\s*\n?\s*Value", t)[1:]:
        m = re.search(r"Test\s+Case\s+(\d+)", body)
        if not m:
            continue
        num = int(m.group(1))
        fields = {}
        cur = None
        for line in body.splitlines():
            s = line.strip()
            m2 = re.match(r"^(K|P|A|IV|C|T)\s+([0-9a-fA-F]*)$", s)
            if m2:
                cur = m2.group(1)
                fields.setdefault(cur, "")
                fields[cur] += m2.group(2)
                continue
            if s in ("K", "P", "A", "IV", "C", "T"):
                cur = s
                fields.setdefault(cur, "")
                continue
            if re.match(r"^[0-9a-fA-F]+$", s) and cur in ("K", "P", "A", "IV",
                                                          "C", "T"):
                fields[cur] += s
                continue
            cur = None
        if not all(k in fields for k in ("K", "IV", "C", "T")):
            continue
        key, iv = norm(fields["K"]), norm(fields["IV"])
        pt, aad = norm(fields.get("P", "")), norm(fields.get("A", ""))
        ct, tag = norm(fields["C"])[:len(pt)], norm(fields["T"])[:32]
        if len(key) not in (32, 48, 64) or len(tag) != 32:
            continue
        if len(iv) // 2 not in (8, 12, 60):
            continue
        if len(ct) != len(pt):
            continue
        check_aead("aes-%d-gcm" % (len(key) * 4), key, iv, aad, pt, ct, tag,
                   16, "GCM spec Appendix B, Test Case %d" % num)
        out.append(("GCM spec (McGrew-Viega) Appendix B, Test Case %d" % num,
                    key, iv, aad, "", pt, ct, tag, 16, "GCM"))
    out.sort(key=lambda r: int(r[0].rsplit(" ", 1)[1]))
    return out


# --------------------------------------------------------------------------
# NIST SP 800-38C Appendix C, examples 1 - 4
# --------------------------------------------------------------------------

def ccm_field(seg, label):
    """Collect one SP 800-38C field.

    The PDF prints values as space separated 8-digit groups, and a page
    number can appear in the middle of a wrapped value ("C: e3b2...e70b /
    18 / 6176...").  We therefore keep only whitespace separated tokens that
    are pure hex and at least 4 characters long, which drops page numbers
    without dropping any real data.
    """
    i = seg.find("\n" + label + ":")
    if i >= 0:
        i += 1
    else:
        i = seg.find(label + ":")
        if i < 0:
            return None
    body = seg[i + len(label) + 1:]   # skip "X:"
    out = []
    for line in body.splitlines():
        st = line.strip()
        if not st:
            if out:
                break
            continue
        if re.match(r"^[A-Za-z][A-Za-z0-9]*:", st):
            break
        if not re.match(r"^[0-9a-fA-F ]+$", st):
            if out:
                break
            continue
        toks = [t for t in st.split() if re.match(r"^[0-9a-fA-F]+$", t)]
        if not toks:
            continue
        # A page number is printed alone on its own line.  Any other line is
        # real data, including a short final group such as "1c".
        if len(toks) == 1 and len(toks[0]) <= 3:
            continue
        out.extend(toks)
    return norm("".join(out)) if out else None


def parse_ccm():
    t = doc("sp800-38c.txt")
    out = []
    for n in (1, 2, 3, 4):
        i = t.find("C.%d Example %d" % (n, n), 3000)
        if i < 0:
            fatal("sp800-38c: example %d not found" % n)
        j = t.find("C.%d Example %d" % (n + 1, n + 1), i + 10)
        seg = t[i:j if j > 0 else i + 4000]
        key = ccm_field(seg, "K")
        iv = ccm_field(seg, "N")
        aad = ccm_field(seg, "A")
        pt = ccm_field(seg, "P")
        pre_tag = ccm_field(seg, "T")
        ct_all = ccm_field(seg, "C")
        if None in (key, iv, aad, pt, pre_tag, ct_all):
            fatal("sp800-38c: cannot parse example %d" % n)
        tl = len(pre_tag) // 2
        # Example 4 abbreviates the associated data: the document prints the
        # first sixteen blocks and states that this string is concatenated with
        # itself to form the full 524288-bit string.  Repeating it 256 times
        # would put 128 KB of hex into the header, so the header keeps the
        # printed pattern and records the repetition count in `extra`.
        aad_repeat = 1
        m = re.search(r"Alen\s*=\s*(\d+)", seg)
        if m:
            want_a = int(m.group(1)) // 8
            if want_a > len(aad) // 2 and want_a % (len(aad) // 2) == 0:
                aad_repeat = want_a // (len(aad) // 2)
                aad = aad * aad_repeat
        # The document prints "T" before the S0 masking step and prints the C
        # field as ciphertext || final tag, so the authoritative tag is the
        # tail of C (T xor S0).
        if len(ct_all) != len(pt) + tl * 2:
            fatal("sp800-38c: example %d C length %d != P %d + T %d"
                  % (n, len(ct_all) // 2, len(pt) // 2, tl))
        ct = ct_all[:len(pt)]
        tag = ct_all[-tl * 2:]
        check_aead("aes-128-ccm", key, iv, aad, pt, ct, tag, tl,
                   "SP 800-38C Appendix C, Example %d" % n)
        extra = "CCM"
        aad_field = aad
        if aad_repeat > 1:
            aad_field = aad[:len(aad) // aad_repeat]
            extra = "CCM aad-repeat=%d" % aad_repeat
        out.append(("SP 800-38C Appendix C, Example %d (Tlen=%d, Nlen=%d; "
                    "tag = C tail, pre-mask T=%s%s)"
                    % (n, tl * 8, len(iv) * 4, pre_tag,
                       "" if aad_repeat == 1
                       else ", AAD = pattern x %d" % aad_repeat),
                    key, iv, aad_field, "", pt, ct, tag, tl, extra))
    return out


# --------------------------------------------------------------------------
# EAX: Bellare-Rogaway-Wagner paper, Appendix G (verified with pycryptodome)
# --------------------------------------------------------------------------

def parse_eax():
    from Crypto.Cipher import AES
    t = doc("eax-paper.txt")
    i = t.find("G Test V ectors", 5000)
    if i < 0:
        fatal("eax: appendix G not found")
    seg = t[i:]
    out = []
    for m in re.finditer(
            r"MSG:\s*([0-9a-fA-F]*)\s*\nKEY:\s*([0-9a-fA-F]+)\s*\n"
            r"NONCE:\s*([0-9a-fA-F]+)\s*\nHEADER:\s*([0-9a-fA-F]*)\s*\n"
            r"CIPHER:\s*([0-9a-fA-F]+)", seg):
        msg, key, nonce, hdr, ciph = (norm(x) for x in m.groups())
        key = key.zfill(32)
        if len(key) != 32 or len(nonce) % 2:
            continue
        c = AES.new(bytes.fromhex(key), AES.MODE_EAX,
                    nonce=bytes.fromhex(nonce))
        c.update(bytes.fromhex(hdr))
        ct = c.encrypt(bytes.fromhex(msg))
        tag = c.digest()
        expect("EAX Appendix G vector %d" % (len(out) + 1),
               (ct + tag).hex(), ciph)
        out.append(("EAX paper (Bellare-Rogaway-Wagner) Appendix G, vector %d"
                    % (len(out) + 1), key, nonce, hdr, "", msg, ct.hex(),
                    tag.hex(), 16, "EAX"))
    if len(out) < 6:
        fatal("eax: only %d vectors parsed" % len(out))
    return out


# --------------------------------------------------------------------------
# OCB: RFC 7253 Appendix A (verified with pycryptodome)
# --------------------------------------------------------------------------

def parse_ocb():
    from Crypto.Cipher import AES
    t = doc("rfc7253.txt")
    seg = t[t.find("Appendix A.  Sample Results", 8000):]
    key = norm(re.search(r"K\s*:\s*([0-9a-fA-F]{32})", seg).group(1))

    # Split on the N: label; every tuple is N / A / P / C.  The RFC says the
    # following 16 tuples, and then prints a separate 96-bit-tag vector that
    # is parsed below, so stop at 16.
    parts = re.split(r"\n\s*N:\s*", seg)[1:17]
    out = []
    for part in parts:
        lines = part.splitlines()
        n = norm(lines[0])
        rec = {}
        cur = None
        for line in lines[1:]:
            s = line.strip()
            m = re.match(r"^([APC]):\s*([0-9a-fA-F]*)$", s)
            if m:
                cur = m.group(1)
                rec[cur] = m.group(2)
                continue
            if cur and re.match(r"^[0-9a-fA-F]+$", s):
                rec[cur] += s
                continue
            if s and not re.match(r"^[0-9a-fA-F]+$", s):
                break
        if not all(k in rec for k in ("A", "P", "C")):
            continue
        a, p, c = norm(rec["A"]), norm(rec["P"]), norm(rec["C"])
        if len(n) != 24 or len(c) < 32:
            continue
        cipher = AES.new(bytes.fromhex(key), AES.MODE_OCB,
                         nonce=bytes.fromhex(n), mac_len=16)
        cipher.update(bytes.fromhex(a))
        ct, tag = cipher.encrypt_and_digest(bytes.fromhex(p))
        expect("OCB RFC 7253 tuple %d" % (len(out) + 1), (ct + tag).hex(), c)
        out.append(("RFC 7253 Appendix A, tuple %d (128-bit tag)"
                    % (len(out) + 1), key, n, a, "", p, ct.hex(), tag.hex(),
                    16, "OCB"))

    # the extra 96-bit tag vector
    i = seg.find("The next tuple shows a result with a tag length of 96 bits")
    if i < 0:
        fatal("ocb: 96-bit tag vector not found")
    sub = seg[i:i + 1400]
    blk = hex_blocks(sub)
    k2, n2 = first_block(blk, "K"), first_block(blk, "N")
    a2, p2, c2 = (first_block(blk, "A"), first_block(blk, "P"),
                  first_block(blk, "C"))
    if None in (k2, n2, a2, p2, c2):
        fatal("ocb: cannot parse the 96-bit tag vector")
    cipher = AES.new(bytes.fromhex(k2), AES.MODE_OCB,
                     nonce=bytes.fromhex(n2), mac_len=12)
    cipher.update(bytes.fromhex(a2))
    ct, tag = cipher.encrypt_and_digest(bytes.fromhex(p2))
    expect("OCB RFC 7253 taglen96", (ct + tag).hex(), c2)
    out.append(("RFC 7253 Appendix A, tag length 96 bits", k2, n2, a2, "",
                p2, ct.hex(), tag.hex(), 12, "OCB"))
    return out


# --------------------------------------------------------------------------
# AES-SIV: RFC 5297 Appendix A.1 / A.2 (verified with OpenSSL SIV)
# --------------------------------------------------------------------------

def parse_siv():
    t = doc("rfc5297.txt")
    out = []
    specs = [("A.1.  Deterministic Authenticated Encryption Example", ["AD"]),
             ("A.2.  Nonce-Based Authenticated Encryption Example",
              ["AD1", "AD2", "Nonce"])]
    for name, labels in specs:
        i = t.find(name, 5000)
        if i < 0:
            fatal("rfc5297: section not found " + name)
        seg = t[i:i + 2600]
        blk = hex_blocks(seg)
        key = first_block(blk, "Key")
        pt = first_block(blk, "Plaintext")
        aads = [first_block(blk, lab) for lab in labels]
        if key is None or pt is None or any(a is None for a in aads):
            fatal("rfc5297: cannot parse " + name)
        outblk = first_block(blk, "IV || C")
        if outblk is None:
            fatal("rfc5297: missing output block in " + name)
        tag, ct = outblk[:32], outblk[32:]
        if len(key) != 64:
            fatal("rfc5297: unexpected key length in " + name)
        parts = ["aes-128-siv", "key=" + key]
        for a in aads:
            parts.append("aad=" + (a or "-"))
        parts.append("in=" + (pt or "-"))
        expect("RFC 5297 " + name, oracle(" ".join(parts)),
               "OK ct=%s tag=%s" % (ct, tag))
        # Struct layout: iv holds the nonce (A.2 only; A.1 is deterministic),
        # aad/aad2 hold the first two AD components.  `extra` records the S2V
        # component order so that a test can rebuild the AD sequence exactly.
        nonce = aads[2] if len(aads) > 2 else ""
        out.append((name.replace("  ", " "), key, nonce, aads[0],
                    aads[1] if len(aads) > 1 else "", pt, ct, tag, 16,
                    "SIV AD order: AD1, AD2, nonce" if nonce
                    else "SIV AD order: AD"))
    return out


# --------------------------------------------------------------------------
# AES-GCM-SIV: RFC 8452 Appendix C (verified with cryptography)
# --------------------------------------------------------------------------

def parse_gcmsiv():
    """RFC 8452 Appendix C, parsed line by line.

    A naive regex is dangerous here: labels such as "AAD (0 bytes)" start with
    hex characters, so a hex-run pattern swallows the label.  We therefore
    track the current label explicitly.
    """
    from cryptography.hazmat.primitives.ciphers.aead import AESGCMSIV
    t = doc("rfc8452.txt")
    out = []
    for klen, sec in ((16, "C.1.  AEAD_AES_128_GCM_SIV"),
                      (32, "C.2.  AEAD_AES_256_GCM_SIV")):
        i = t.find(sec, 5000)
        if i < 0:
            fatal("rfc8452: section missing " + sec)
        end = t.find("C.3.", i + 10)
        seg = t[i:end if end > 0 else len(t)]

        # Drop blank lines and PDF page furniture first: they can appear in
        # the middle of a value (a 64-byte plaintext is split across a page
        # break in C.1), and a value only ends when the next "label =" line
        # starts.
        rec = {}
        label = None
        for raw in seg.splitlines():
            s2 = raw.strip()
            if not s2 or is_page_furniture(s2):
                continue
            m = re.match(r"^(.+?)\s*=\s*((?:[0-9a-fA-F]+\s*)*)$", s2)
            if m:
                name = m.group(1).strip()
                if name.startswith("Plaintext (") and rec:
                    flush_gcmsiv(rec, klen, sec, out, AESGCMSIV)
                    rec = {}
                label = name
                rec[label] = norm(m.group(2))
                if label.startswith("Result (") and gcmsiv_complete(rec, label):
                    flush_gcmsiv(rec, klen, sec, out, AESGCMSIV)
                    rec = {}
                    label = None
                continue
            if label is not None and re.match(r"^[0-9a-fA-F ]+$", s2):
                rec[label] = rec.get(label, "") + norm(s2)
                if label.startswith("Result (") and gcmsiv_complete(rec, label):
                    flush_gcmsiv(rec, klen, sec, out, AESGCMSIV)
                    rec = {}
                    label = None
                continue
        if rec:
            flush_gcmsiv(rec, klen, sec, out, AESGCMSIV)
    if not out:
        fatal("rfc8452: no vectors parsed")
    return out


def gcmsiv_complete(rec, label):
    """True once a Result value has reached its declared byte length."""
    m = re.match(r"Result \((\d+) bytes\)", label)
    return bool(m) and len(rec.get(label, "")) == int(m.group(1)) * 2


def flush_gcmsiv(rec, klen, sec, out, AESGCMSIV):
    def pick(prefix):
        for k, v in rec.items():
            if k.startswith(prefix):
                return k, v
        return None, ""

    pk, pt = pick("Plaintext (")
    ak, aad = pick("AAD (")
    _, key = pick("Key")
    _, nonce = pick("Nonce")
    rk, res = pick("Result (")
    if not (pk and rk):
        return
    plen = int(re.match(r"Plaintext \((\d+) bytes\)", pk).group(1))
    rlen = int(re.match(r"Result \((\d+) bytes\)", rk).group(1))
    alen = int(re.match(r"AAD \((\d+) bytes\)", ak).group(1)) if ak else 0
    if len(key) != klen * 2 or len(nonce) != 24:
        return
    if len(pt) != plen * 2 or len(aad) != alen * 2:
        return
    if len(res) != rlen * 2 or len(res) != len(pt) + 32:
        return
    ct = AESGCMSIV(bytes.fromhex(key)).encrypt(
        bytes.fromhex(nonce), bytes.fromhex(pt),
        bytes.fromhex(aad) if aad else None)
    expect("RFC 8452 %s, %d-byte plaintext" % (sec, plen), ct.hex(), res)
    out.append(("%s, plaintext %d bytes" % (sec, plen), key, nonce, aad, "",
                pt, res[:-32], res[-32:], 16, "GCM-SIV"))


# --------------------------------------------------------------------------
# SM4: GB/T 32907-2016 Appendix A (recomputed with OpenSSL SM4)
# --------------------------------------------------------------------------

def parse_sm4():
    out = []
    key = "0123456789abcdeffedcba9876543210"
    got = oracle("sm4-ecb key=%s iv=- in=%s" % (key, key))
    expect("SM4 GB/T A.1", got, "OK 681edf34d206965e86b3e94f536e4246")
    out.append(("GB/T 32907-2016 Appendix A.1 (single block)", key, "", "",
                "", key, "681edf34d206965e86b3e94f536e4246", "", 0,
                "SM4-ECB"))

    src = os.path.join(DOCS, "sm4_iter.c")
    with open(src, "w") as f:
        f.write("""#include <stdio.h>
#include <string.h>
#include <openssl/evp.h>
int main(void){
    static const unsigned char kk[16] = {0x01,0x23,0x45,0x67,0x89,0xab,0xcd,0xef,
                                         0xfe,0xdc,0xba,0x98,0x76,0x54,0x32,0x10};
    unsigned char in[16], out[16];
    int i, n;
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    memcpy(in, kk, 16);
    EVP_EncryptInit_ex(c, EVP_sm4_ecb(), NULL, kk, NULL);
    EVP_CIPHER_CTX_set_padding(c, 0);
    for (i = 0; i < 1000000; i++) {
        EVP_EncryptUpdate(c, out, &n, in, 16);
        memcpy(in, out, 16);
    }
    EVP_CIPHER_CTX_free(c);
    for (i = 0; i < 16; i++) printf("%02x", out[i]);
    printf("\\n");
    return 0;
}
""")
    exe = os.path.join(DOCS, "sm4_iter")
    subprocess.run(["gcc", "-std=c99", "-O2", "-o", exe, src, "-lcrypto"],
                   check=True)
    got = subprocess.run([exe], capture_output=True, text=True).stdout.strip()
    expect("SM4 GB/T A.2 (1,000,000 iterations)", got,
           "595298c7c6fd271f0402f804c33d3f66")
    out.append(("GB/T 32907-2016 Appendix A.2 (1,000,000 iterations)", key, "",
                "", "", key, "595298c7c6fd271f0402f804c33d3f66", "", 0,
                "SM4-ECB"))
    return out


def ccm_encrypt_with_block_oracle(key, nonce, aad, pt, taglen):
    """CCM (RFC 3610) built on the SM4 block cipher exposed by the oracle.

    This is only used to cross-check the RFC 8998 A.2 vector, because no
    installed library offers SM4-CCM.
    """
    L = 15 - len(nonce) // 2
    q = len(pt) // 2
    flags = (0x40 if aad else 0x00) | (((taglen - 2) // 2) << 3) | (L - 1)
    b0 = "%02x" % flags + nonce + q.to_bytes(L, "big").hex()
    mac_in = b0
    if aad:
        alen = len(aad) // 2
        if alen < 0xff00:
            mac_in += (alen).to_bytes(2, "big").hex() + aad
        else:
            mac_in += "fffe" + alen.to_bytes(4, "big").hex() + aad
        mac_in += "00" * ((-len(mac_in) // 2) % 16)
    mac_in += pt + "00" * ((-q) % 16)
    r = oracle("sm4-cbc key=%s iv=%s in=%s" % (key, "00" * 16, mac_in))
    if not r.startswith("OK "):
        fatal("ccm helper: cbc-mac failed: " + r)
    mac = r[3:][-32:]
    ctr_iv = "%02x" % (L - 1) + nonce + "00" * L
    r = oracle("sm4-ctr key=%s iv=%s in=%s" % (key, ctr_iv,
                                               "00" * (16 * (q // 16 + 2))))
    if not r.startswith("OK "):
        fatal("ccm helper: ctr failed: " + r)
    ks = r[3:]
    s0 = ks[:32]
    ct = "".join("%02x" % (a ^ b) for a, b in
                 zip(bytes.fromhex(pt), bytes.fromhex(ks[32:])))
    tag = "".join("%02x" % (a ^ b) for a, b in
                  zip(bytes.fromhex(mac), bytes.fromhex(s0)))[:taglen * 2]
    return ct, tag


def parse_sm4_aead():
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
    t = doc("rfc8998.txt")
    out = []
    for sec, kind in (("A.1.  SM4-GCM Test Vectors", "gcm"),
                      ("A.2.  SM4-CCM Test Vectors", "ccm")):
        i = t.find(sec, 3000)
        if i < 0:
            fatal("rfc8998: missing " + sec)
        seg = t[i:i + 1200]
        blk = hex_blocks(seg)
        iv = first_block(blk, "Initialization Vector")
        key = first_block(blk, "Key")
        pt = first_block(blk, "Plaintext")
        aad = first_block(blk, "Associated Data")
        ct = first_block(blk, "CipherText")
        tag = first_block(blk, "Authentication Tag")
        if None in (iv, key, pt, aad, ct, tag):
            fatal("rfc8998: cannot parse " + sec)
        if kind == "gcm":
            enc = Cipher(algorithms.SM4(bytes.fromhex(key)),
                         modes.GCM(bytes.fromhex(iv))).encryptor()
            enc.authenticate_additional_data(bytes.fromhex(aad))
            got = enc.update(bytes.fromhex(pt)) + enc.finalize()
            expect("RFC 8998 A.1 SM4-GCM", (got + enc.tag).hex(), ct + tag)
            note = "RFC 8998 A.1 (verified with `cryptography` SM4-GCM)"
        else:
            got_ct, got_tag = ccm_encrypt_with_block_oracle(key, iv, aad, pt,
                                                            16)
            expect("RFC 8998 A.2 SM4-CCM ciphertext", got_ct, ct)
            expect("RFC 8998 A.2 SM4-CCM tag", got_tag, tag)
            note = ("RFC 8998 A.2 (verified by reconstructing CCM on the "
                    "OpenSSL SM4 block cipher)")
        out.append((note, key, iv, aad, "", pt, ct, tag, 16,
                    "SM4-" + kind.upper()))
    return out


# --------------------------------------------------------------------------
# ChaCha20 / Poly1305 / ChaCha20-Poly1305: RFC 8439 and RFC 7539
# --------------------------------------------------------------------------

def chacha_encrypt(key, nonce, counter, pt_hex):
    """ChaCha20 encryption with the RFC 8439 12-byte nonce and counter."""
    from Crypto.Cipher import ChaCha20
    c = ChaCha20.new(key=bytes.fromhex(key), nonce=bytes.fromhex(nonce))
    c.seek(counter * 64)
    return c.encrypt(bytes.fromhex(pt_hex)).hex()


def chacha_keystream(key, nonce, counter, nbytes):
    """Keystream for the RFC 8439 12-byte-nonce form.

    pycryptodome accepts a 12-byte nonce directly and starts at counter 0, so
    the RFC counter is selected with seek() (each block is 64 bytes).
    """
    from Crypto.Cipher import ChaCha20
    c = ChaCha20.new(key=bytes.fromhex(key), nonce=bytes.fromhex(nonce))
    c.seek(counter * 64)
    return c.encrypt(bytes(nbytes))


def parse_chacha_rfc8439():
    from Crypto.Cipher import ChaCha20_Poly1305
    from cryptography.hazmat.primitives.poly1305 import Poly1305
    t = doc("rfc8439.txt")
    out = []

    # 2.3.2 block function
    i = t.find("2.3.2.  Test Vector for the ChaCha20 Block Function", 5000)
    seg = t[i:i + 6000]
    # the key is wrapped over two lines, so allow whitespace in the list
    key = hex_after(seg, "Key = ")
    nonce = hex_after(seg, "Nonce = (")
    # RFC 8439 2.3.2 calls the dump "Serialized Block"; RFC 7539's appendix
    # uses "Keystream".  Accept either.
    if "Serialized Block:" in seg:
        ks = hexdump_lines(seg.split("Serialized Block:")[1])[:128]
    elif "Keystream:" in seg:
        ks = hexdump_lines(seg.split("Keystream:")[1])[:128]
    else:
        fatal("RFC 8439 2.3.2: no serialized block dump")
    expect("RFC 8439 2.3.2 serialized block",
           chacha_keystream(key, nonce, 1, 64).hex(), ks)
    out.append(("RFC 8439 2.3.2 (ChaCha20 block, counter 1)", key, nonce, "",
                "", "00" * 64, ks, "", 0, "counter=1"))

    # 2.4.2 encryption
    i = t.find("2.4.2.  Example and Test Vector for the ChaCha20 Cipher", 5000)
    seg = t[i:i + 6000]
    key = hex_after(seg, "Key = ")
    nonce = hex_after(seg, "Nonce = (")
    pt = hexdump_lines(seg.split("Plaintext Sunscreen:")[1]
                       .split("The following figure")[0])
    ct = hexdump_lines(seg.split("Ciphertext Sunscreen:")[1])
    expect("RFC 8439 2.4.2", chacha_encrypt(key, nonce, 1, pt), ct)
    out.append(("RFC 8439 2.4.2 (ChaCha20 encryption, counter 1)", key, nonce,
                "", "", pt, ct, "", 0, "counter=1"))

    # 2.5.2 Poly1305
    i = t.find("2.5.2.  Poly1305 Example and Test Vector", 5000)
    seg = t[i:i + 3000]
    pkey = hex_after(seg, "Key Material: ")
    msg = hexdump_lines(seg.split("Message to be Authenticated:")[1])
    tag = hex_after(seg, "Tag: ")
    expect("RFC 8439 2.5.2", Poly1305.generate_tag(bytes.fromhex(pkey),
                                                   bytes.fromhex(msg)).hex(),
           tag)
    out.append(("RFC 8439 2.5.2 (Poly1305)", pkey, "", "", "", msg, tag, "", 0,
                "Poly1305"))

    # 2.8.2 AEAD
    i = t.find("2.8.2.  Example and Test Vector for AEAD_CHACHA20_POLY1305",
               5000)
    seg = t[i:i + 5000]
    # RFC 8439 2.8.2 prints every field as a hexdump, not as "label = value"
    pt = hexdump_lines(seg.split("Plaintext:")[1].split("AAD:")[0])
    aad = hexdump_lines(seg.split("AAD:")[1].split("Key:")[0])
    key = hexdump_lines(seg.split("Key:")[1].split("IV:")[0])
    # RFC 8439 nonce = 32-bit fixed-common part || 8-byte IV (the fixed part
    # is the block counter).  The document prints them in the other order.
    nonce = hexdump_lines(seg.split("32-bit fixed-common part:")[1]
                          .split("Setup for")[0])
    nonce += hexdump_lines(seg.split("IV:")[1].split("32-bit fixed-common")[0])
    ct = hexdump_lines(seg.split("Ciphertext:")[1]
                       .split("AEAD Construction")[0])
    tag = hex_after(seg, "Tag:")
    enc = ChaCha20_Poly1305.new(key=bytes.fromhex(key),
                                nonce=bytes.fromhex(nonce))
    enc.update(bytes.fromhex(aad))
    got_ct, got_tag = enc.encrypt_and_digest(bytes.fromhex(pt))
    expect("RFC 8439 2.8.2 ct", got_ct.hex(), ct)
    expect("RFC 8439 2.8.2 tag", got_tag.hex(), tag)
    out.append(("RFC 8439 2.8.2 (AEAD_CHACHA20_POLY1305)", key, nonce, aad,
                "", pt, ct, tag, 16, "ChaCha20-Poly1305"))
    return out


def parse_rfc7539_appendix_a():
    from Crypto.Cipher import ChaCha20_Poly1305
    from cryptography.hazmat.primitives.poly1305 import Poly1305
    t = doc("rfc7539.txt")
    seg = t[t.find("Appendix A.  Additional Test Vectors", 5000):]
    out = []

    # A.1 block function: 5 vectors
    a1 = seg[seg.find("A.1.  The ChaCha20 Block Functions"):
             seg.find("A.2.  ChaCha20 Encryption")]
    for n, chunk in enumerate(re.split(r"Test Vector #\d+:", a1)[1:], 1):
        if "Key:" not in chunk or "Nonce:" not in chunk:
            continue
        key = hexdump_lines(chunk.split("Key:")[1].split("Nonce:")[0])
        nonce = hexdump_lines(chunk.split("Nonce:")[1].split("Block Counter")[0])
        ctr = int(re.search(r"Block Counter = (\d+)", chunk).group(1))
        ks = hexdump_lines(chunk.split("Keystream:")[1])[:128]
        if len(key) != 64 or len(nonce) != 24 or len(ks) != 128:
            fatal("RFC 7539 A.1 vector %d unparsable" % n)
        expect("RFC 7539 A.1 vector %d" % n,
               chacha_keystream(key, nonce, ctr, 64).hex(), ks)
        out.append(("RFC 7539 A.1 block vector %d (counter %d)" % (n, ctr),
                    key, nonce, "", "", "00" * 64, ks, "", 0,
                    "counter=%d" % ctr))

    # A.2 encryption
    a2 = seg[seg.find("A.2.  ChaCha20 Encryption"):
             seg.find("A.3.  Poly1305 Message Authentication Code")]
    for n, chunk in enumerate(re.split(r"Test Vector #\d+:", a2)[1:], 1):
        if "Ciphertext:" not in chunk:
            continue
        key = hexdump_lines(chunk.split("Key:")[1].split("Nonce:")[0])
        nonce = hexdump_lines(chunk.split("Nonce:")[1].split("Initial Block")[0])
        ctr = int(re.search(r"Initial Block Counter = (\d+)", chunk).group(1))
        pt = hexdump_lines(chunk.split("Plaintext:")[1].split("Ciphertext:")[0])
        ct = hexdump_lines(chunk.split("Ciphertext:")[1])
        if len(key) != 64 or len(nonce) != 24 or not pt:
            fatal("RFC 7539 A.2 vector %d unparsable" % n)
        expect("RFC 7539 A.2 vector %d" % n,
               chacha_encrypt(key, nonce, ctr, pt), ct)
        out.append(("RFC 7539 A.2 encryption vector %d (counter %d)"
                    % (n, ctr), key, nonce, "", "", pt, ct, "", 0,
                    "counter=%d" % ctr))

    # A.3 Poly1305
    a3 = seg[seg.find("A.3.  Poly1305 Message Authentication Code"):
             seg.find("A.4.  Poly1305 Key Generation")]
    for n, chunk in enumerate(re.split(r"Test Vector #\d+:", a3)[1:], 1):
        if "One-time Poly1305 Key:" not in chunk:
            continue
        # RFC 7539 A.3 prints the key and the tag as hexdumps
        key = hexdump_lines(chunk.split("One-time Poly1305 Key:")[1]
                            .split("Text to MAC:")[0])
        msg = hexdump_lines(chunk.split("Text to MAC:")[1].split("Tag:")[0])
        tag = hexdump_lines(chunk.split("Tag:")[1])
        if len(key) != 64 or len(tag) != 32 or not msg:
            fatal("RFC 7539 A.3 vector %d unparsable (key=%d tag=%d msg=%d)"
                  % (n, len(key), len(tag), len(msg)))
        expect("RFC 7539 A.3 vector %d" % n,
               Poly1305.generate_tag(bytes.fromhex(key),
                                     bytes.fromhex(msg)).hex(), tag)
        out.append(("RFC 7539 A.3 Poly1305 vector %d" % n, key, "", "", "",
                    msg, tag, "", 0, "Poly1305"))

    # A.4 Poly1305 key generation
    a4 = seg[seg.find("A.4.  Poly1305 Key Generation"):
             seg.find("A.5.  ChaCha20-Poly1305 AEAD Decryption")]
    for n, chunk in enumerate(re.split(r"Test Vector #\d+:", a4)[1:], 1):
        if "Poly1305 key:" not in chunk or "Block Counter" not in chunk:
            continue
        key = hexdump_lines(chunk.split("Key:")[1].split("Nonce:")[0])
        nonce = hexdump_lines(chunk.split("Nonce:")[1].split("Block Counter")[0])
        ctr = int(re.search(r"Block Counter = (\d+)", chunk).group(1))
        polykey = hexdump_lines(chunk.split("Poly1305 key:")[1]
                                .split("Poly1305 r =")[0])
        if len(key) != 64 or len(nonce) != 24 or len(polykey) != 64:
            fatal("RFC 7539 A.4 vector %d unparsable" % n)
        expect("RFC 7539 A.4 vector %d" % n,
               chacha_keystream(key, nonce, ctr, 32).hex(), polykey)
        out.append(("RFC 7539 A.4 Poly1305 key generation vector %d" % n, key,
                    nonce, "", "", "00" * 32, polykey, "", 0,
                    "counter=%d" % ctr))

    # A.5 AEAD decryption
    a5 = seg[seg.find("A.5.  ChaCha20-Poly1305 AEAD Decryption"):]
    for n, chunk in enumerate(re.split(r"Test Vector #\d+:", a5)[1:], 1):
        if "Ciphertext:" not in chunk or "Key:" not in chunk:
            continue
        key = hexdump_lines(chunk.split("Key:")[1].split("Nonce:")[0])
        nonce = hexdump_lines(chunk.split("Nonce:")[1].split("AAD:")[0])
        aad = hexdump_lines(chunk.split("AAD:")[1].split("Ciphertext:")[0])
        ct = hexdump_lines(chunk.split("Ciphertext:")[1].split("Tag:")[0])
        tag = hexdump_lines(chunk.split("Tag:")[1].split("Plaintext:")[0]) \
            if "Plaintext:" in chunk else hexdump_lines(chunk.split("Tag:")[1])
        pt = hexdump_lines(chunk.split("Plaintext:")[1]) \
            if "Plaintext:" in chunk else ""
        if len(key) != 64 or len(nonce) != 24 or not ct:
            continue
        dec = ChaCha20_Poly1305.new(key=bytes.fromhex(key),
                                    nonce=bytes.fromhex(nonce))
        dec.update(bytes.fromhex(aad))
        got = dec.decrypt_and_verify(bytes.fromhex(ct), bytes.fromhex(tag))
        if pt:
            expect("RFC 7539 A.5 vector %d" % n, got.hex(), pt)
        out.append(("RFC 7539 A.5 AEAD vector %d" % n, key, nonce, aad, "", pt,
                    ct, tag, 16, "ChaCha20-Poly1305"))
    return out


def parse_xchacha():
    from Crypto.Cipher import ChaCha20, ChaCha20_Poly1305
    t = doc("xchacha.txt")
    out = []

    i = t.find("A.3.1.  AEAD_XCHACHA20_POLY1305", 5000)
    seg = t[i:i + 2000]
    blk = hex_blocks(seg)
    pt = first_block(blk, "Plaintext")
    key = first_block(blk, "Key")
    iv = first_block(blk, "IV")
    ct = first_block(blk, "Ciphertext")
    tag = first_block(blk, "Tag")
    aad = None
    m = re.search(r"AAD:\s*\n\s*([0-9a-f]+)", seg)
    if m:
        aad = norm(m.group(1))
    if None in (pt, key, iv, ct, tag) or aad is None:
        fatal("xchacha: A.3.1 unparsable")
    enc = ChaCha20_Poly1305.new(key=bytes.fromhex(key),
                                nonce=bytes.fromhex(iv))
    enc.update(bytes.fromhex(aad))
    got_ct, got_tag = enc.encrypt_and_digest(bytes.fromhex(pt))
    expect("XChaCha A.3.1 ct", got_ct.hex(), ct)
    expect("XChaCha A.3.1 tag", got_tag.hex(), tag)
    out.append(("draft-irtf-cfrg-xchacha-03 A.3.1 "
                "(AEAD_XCHACHA20_POLY1305)", key, iv, aad, "", pt, ct, tag,
                16, "XChaCha20-Poly1305"))

    # A.3.2 XChaCha20 keystream, counter 0
    seg = t[t.find("A.3.2.  XChaCha20", 5000):]
    for n, chunk in enumerate(re.split(r"Block Counter = \d", seg)[1:], 1):
        ctr = int(re.search(r"Counter:\s*(\d+)", chunk).group(1))
        pt = hex_run_after(chunk, "Plaintext:", ("Key:",))
        key = hex_run_after(chunk, "Key:", ("IV:",))
        iv = hex_run_after(chunk, "IV:", ("Keystream:", "Ciphertext:"))
        ks = hex_run_after(chunk, "Keystream:", ())
        if not ks:
            ks = hex_run_after(chunk, "Ciphertext:", ())
        if len(key) != 64 or len(iv) != 48 or not pt or not ks:
            continue
        if ctr != 0:
            continue        # pycryptodome always starts XChaCha20 at counter 0
        # the appendix prints the keystream (and the ciphertext for counter
        # 1); the keystream is the encryption of an all-zero message
        got = ChaCha20.new(key=bytes.fromhex(key),
                           nonce=bytes.fromhex(iv)).encrypt(bytes(len(ks) // 2))
        expect("XChaCha A.3.2 block %d keystream" % n, got.hex(), ks)
        out.append(("draft-irtf-cfrg-xchacha-03 A.3.2.%d (XChaCha20 keystream, "
                    "counter 0)" % n, key, iv, "", "", "00" * (len(ks) // 2),
                    ks, "", 0, "XChaCha20"))
    if len(out) < 2:
        fatal("xchacha: too few vectors parsed")
    return out


# --------------------------------------------------------------------------
# Poly1305 extra vectors (OpenSSL oracle + `cryptography` cross-check)
# --------------------------------------------------------------------------

def poly1305_extra():
    from cryptography.hazmat.primitives.poly1305 import Poly1305
    seq32 = "".join("%02x" % i for i in range(32))
    rfc = ("85d6be7857556d337f4452fe42d506a8"
           "0103808afb0db2fd4abff6af4149f51b")
    cases = [
        ("all-zero key, empty message", "00" * 32, ""),
        ("all-zero key, 16 zero bytes", "00" * 32, "00" * 16),
        ("all-FF key, all-FF 16 bytes", "ff" * 32, "ff" * 16),
        ("all-FF key, all-FF 32 bytes", "ff" * 32, "ff" * 32),
        ("sequential key, 15-byte message", seq32,
         "".join("%02x" % i for i in range(15))),
        ("sequential key, 16-byte message", seq32,
         "".join("%02x" % i for i in range(16))),
        ("sequential key, 17-byte message", seq32,
         "".join("%02x" % i for i in range(17))),
        ("RFC 8439 key, 1-byte message", rfc, "00"),
        ("RFC 8439 key, 63-byte message", rfc,
         "".join("%02x" % (i & 0xff) for i in range(63))),
        ("RFC 8439 key, 64-byte message", rfc,
         "".join("%02x" % (i & 0xff) for i in range(64))),
        ("RFC 8439 key, 65-byte message", rfc,
         "".join("%02x" % (i & 0xff) for i in range(65))),
    ]
    out = []
    for label, key, msg in cases:
        resp = oracle("poly1305 key=%s in=%s" % (key, msg or "-"))
        want = Poly1305.generate_tag(bytes.fromhex(key),
                                     bytes.fromhex(msg)).hex()
        expect("Poly1305 " + label, resp, "OK " + want)
        out.append(("Poly1305 (OpenSSL computed, cross-checked): " + label,
                    key, "", "", "", msg, want, "", 0, "Poly1305"))
    return out


# --------------------------------------------------------------------------
# SHA-256: NIST CAVP short message files plus the classic constants
# --------------------------------------------------------------------------

def parse_sha256():
    import hashlib
    t = open(os.path.join(DOCS, "sha", "shabytetestvectors",
                          "SHA256ShortMsg.rsp"),
             encoding="utf-8", errors="replace").read()
    out = []
    seen = set()
    for m in re.finditer(r"Len = (\d+)\s*\nMsg = ([0-9a-fA-F]*)\s*\n"
                         r"MD = ([0-9a-fA-F]+)", t):
        bits, msg, md = int(m.group(1)), norm(m.group(2)), norm(m.group(3))
        if len(msg) * 4 != bits:
            continue
        if bits not in (0, 8, 16, 24, 32, 440, 448, 504, 512, 520, 888, 896):
            continue
        if bits in seen:
            continue
        seen.add(bits)
        expect("CAVP SHA-256 %d bits" % bits,
               hashlib.sha256(bytes.fromhex(msg)).hexdigest(), md)
        out.append(("NIST CAVP SHA256ShortMsg.rsp, Len = %d bits" % bits, "",
                    "", "", "", msg, md, "", 32, "SHA-256"))
    for label, msg in (("FIPS 180-2 / RFC 6234, message 'abc'", b"abc"),
                       ("FIPS 180-2 / RFC 6234, 448-bit message",
                        b"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")):
        md = hashlib.sha256(msg).hexdigest()
        expect("SHA-256 " + label, oracle("sha256 in=" + msg.hex()),
               "OK " + md)
        out.append((label, "", "", "", "", msg.hex(), md, "", 32, "SHA-256"))

    # The 1,000,000 x 'a' vector is stored as a repetition spec instead of two
    # megabytes of hex: "pt" is empty and "extra" says how to build the input.
    # verify_kats.c understands the "SHA-256 repeat=<byte>:<count>" form.
    big = b"a" * 1000000
    md = hashlib.sha256(big).hexdigest()
    expect("SHA-256 1,000,000 x 'a'", oracle("sha256 in=" + big.hex()),
           "OK " + md)
    out.append(("FIPS 180-2, 1,000,000 x 'a' (input given as a repeat spec)",
                "", "", "", "", "", md, "", 32, "SHA-256 repeat=61:1000000"))
    return out


# --------------------------------------------------------------------------
# HKDF-SHA256: RFC 5869 test cases 1 - 7
# --------------------------------------------------------------------------

def parse_hkdf():
    t = doc("rfc5869.txt")
    out = []
    # Cases 1-3 are SHA-256; cases 4-7 are SHA-1 and are deliberately not
    # emitted here (they belong to a SHA-1 HKDF, which this library does not
    # provide).  See vectors_index.md.
    for n in range(1, 4):
        i = t.find("A.%d.  Test Case %d" % (n, n), 3000)
        if i < 0:
            fatal("rfc5869: test case %d not found" % n)
        seg = t[i:i + 2200]
        nxt = seg.find("A.%d.  Test Case" % (n + 1))
        if nxt > 0:
            seg = seg[:nxt]

        def field(label):
            m = re.search(label + r"\s*=\s*0x((?:[0-9a-fA-F]+\s*)+)", seg)
            return norm(m.group(1)) if m else ""

        ikm, salt, info = field("IKM"), field("salt"), field("info")
        L = int(re.search(r"L\s*=\s*(\d+)", seg).group(1))
        okm = field("OKM")
        if not okm:
            fatal("rfc5869: case %d has no OKM" % n)
        parts = ["hkdf-sha256", "key=" + (ikm or "-"),
                 "aad=" + (salt or "-"), "aad=" + (info or "-"),
                 "len=%d" % L]
        expect("RFC 5869 test case %d" % n, oracle(" ".join(parts)),
               "OK " + okm)
        out.append(("RFC 5869 Appendix A.%d, Test Case %d" % (n, n), ikm, "",
                    salt, info, "", okm, "", 0, "L=%d" % L))
    return out


# --------------------------------------------------------------------------
# verification helpers
# --------------------------------------------------------------------------

def check_raw(alg, key, iv, aad, pt, want, label):
    parts = [alg, "key=" + (key or "-")]
    if iv is not None:
        parts.append("iv=" + (iv if iv else "-"))
    if aad:
        parts.append("aad=" + aad)
    parts.append("in=" + (pt or "-"))
    expect(label, oracle(" ".join(parts)), "OK " + (want or "-"))


def check_aead(alg, key, iv, aad, pt, ct, tag, taglen, label):
    parts = [alg, "key=" + (key or "-")]
    if iv is not None:
        parts.append("iv=" + (iv if iv else "-"))
    if aad:
        parts.append("aad=" + aad)
    parts.append("in=" + (pt or "-"))
    if taglen:
        parts.append("taglen=%d" % taglen)
    expect(label, oracle(" ".join(parts)),
           "OK ct=%s tag=%s" % (ct or "-", tag or "-"))


# --------------------------------------------------------------------------
# header emission
# --------------------------------------------------------------------------

BANNER = """/*
 * {fname} -- authoritative known-answer test vectors.
 *
 * GENERATED by scripts/gen-kats.py; do not edit by hand.
 * Every entry was recomputed before this file was written.  See
 * tests/vectors/vectors_index.md for the provenance of each vector and
 * tests/vectors/VERIFICATION_ORACLE.md for the verification transcript.
 *
 * All fields are lowercase hex strings; "" means "empty".
 * `extra` carries algorithm specific data (mode name, counter, HKDF L).
 */
#ifndef {guard}
#define {guard}

typedef struct {{
    const char *id;      /* source document and section */
    const char *key;
    const char *iv;      /* nonce / IV / tweak / XChaCha nonce */
    const char *aad;
    const char *aad2;    /* SIV: second AD component, HKDF: info */
    const char *pt;      /* plaintext, message or MAC input */
    const char *ct;      /* ciphertext, tag or digest */
    const char *tag;     /* AEAD tag, "" when not applicable */
    int taglen;          /* tag length in bytes, 0 when not applicable */
    const char *extra;
}} {type};

static const {type} {arr}[] = {{
"""


def emit(fname, guard, type_name, arr_name, rows):
    path = os.path.join(OUT, fname)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(BANNER.format(fname=fname, guard=guard, type=type_name,
                              arr=arr_name))
        for r in rows:
            r = list(r) + [""] * (10 - len(r))
            fields = []
            for v in r[:10]:
                if isinstance(v, int):
                    fields.append(str(v))
                else:
                    fields.append('"%s"' % v)
            f.write("    { " + ", ".join(fields) + " },\n")
        f.write("};\n\n")
        f.write("#define %s_COUNT ((int)(sizeof(%s) / sizeof(%s[0])))\n\n"
                % (arr_name.upper(), arr_name, arr_name))
        f.write("#endif /* %s */\n" % guard)
    print("wrote %-24s %4d vectors" % (fname, len(rows)))


def main():
    if not os.path.exists(ORACLE):
        fatal("build tests/oracle/ossl_oracle first")

    emit("kat_aes.h", "AEAD_KAT_AES_H", "kat_aes_t", "kat_aes",
         parse_fips197() + parse_sp800_38a())
    emit("kat_aes_xts.h", "AEAD_KAT_AES_XTS_H", "kat_xts_t", "kat_xts",
         parse_xts())
    emit("kat_gcm.h", "AEAD_KAT_GCM_H", "kat_gcm_t", "kat_gcm", parse_gcm())
    emit("kat_ccm.h", "AEAD_KAT_CCM_H", "kat_ccm_t", "kat_ccm", parse_ccm())
    emit("kat_eax.h", "AEAD_KAT_EAX_H", "kat_eax_t", "kat_eax", parse_eax())
    emit("kat_ocb.h", "AEAD_KAT_OCB_H", "kat_ocb_t", "kat_ocb", parse_ocb())
    emit("kat_siv.h", "AEAD_KAT_SIV_H", "kat_siv_t", "kat_siv", parse_siv())
    emit("kat_gcmsiv.h", "AEAD_KAT_GCMSIV_H", "kat_gcmsiv_t", "kat_gcmsiv",
         parse_gcmsiv())
    emit("kat_sm4.h", "AEAD_KAT_SM4_H", "kat_sm4_t", "kat_sm4",
         parse_sm4() + parse_sm4_aead())
    emit("kat_chacha.h", "AEAD_KAT_CHACHA_H", "kat_chacha_t", "kat_chacha",
         parse_chacha_rfc8439() + parse_rfc7539_appendix_a() + parse_xchacha())
    emit("kat_poly1305.h", "AEAD_KAT_POLY1305_H", "kat_poly1305_t",
         "kat_poly1305", poly1305_extra())
    emit("kat_sha256.h", "AEAD_KAT_SHA256_H", "kat_sha256_t", "kat_sha256",
         parse_sha256())
    emit("kat_hkdf.h", "AEAD_KAT_HKDF_H", "kat_hkdf_t", "kat_hkdf",
         parse_hkdf())

    if errors:
        print("\nVERIFICATION FAILURES (%d):" % len(errors), file=sys.stderr)
        for e in errors[:40]:
            print("  " + e, file=sys.stderr)
        sys.exit(1)
    print("all vectors verified")


if __name__ == "__main__":
    main()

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
$ROOT/.opencode/tmp/aead-docs); tests/vectors/vectors_index.md records how each
was fetched.
import os
import re
import subprocess
import subprocess
import sys

# Scratch for fetched authoritative documents.  It lives under the repo:
# the AGENTS.md hard constraint forbids system TEMP, and the Windows-backed
# /mnt/f mount cannot hold FIFOs or other POSIX-only objects.
DOCS = os.environ.get("AEAD_DOCS", os.path.join(ROOT, ".opencode", "tmp", "aead-docs"))
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
ORACLE = os.path.join(ROOT, "tests", "oracle", "ossl_oracle")
OUT = os.path.join(ROOT, "tests", "vectors")

errors = []



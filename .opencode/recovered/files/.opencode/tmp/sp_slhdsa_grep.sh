#!/usr/bin/env bash
set -uo pipefail
cd /mnt/f/AEAD
grep -nE "digest|shake|keccak|sha256|sha512|sha3|aead_sha|aead_digest|PRF|H_msg" src/soft/pq_slhdsa.c | head -60


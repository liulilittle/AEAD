#!/usr/bin/env bash
# Read-only: is tctp/poc/CMakeLists.txt an AEAD build marker or a false match?
f=/mnt/f/tctp/poc/CMakeLists.txt
echo "== marker hits =="
grep -oiE 'aead|sve2_kernels|sha256_ce' "$f" | sort | uniq -c
echo "== context lines =="
grep -inE 'aead|sve2_kernels|sha256_ce' "$f" | head -10
echo "== what tctp/poc is =="
ls /mnt/f/tctp/poc 2>/dev/null | head
head -15 "$f" 2>/dev/null


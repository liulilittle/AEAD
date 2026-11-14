#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
echo "--- usage line:"
bash scripts/build-all.sh --help 2>&1 | sed -n '4,5p'
echo "--- unknown flag rejected:"
bash scripts/build-all.sh --bogus > /dev/null 2>&1
echo "  rc=$? (want non-zero)"
echo "--- --no-tree-coverage accepted (dry: only flag parsing + skip message)"
bash -n scripts/build-all.sh && echo "  syntax OK"


#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
bash scripts/check-cxx-matrix.sh --bogus >/dev/null 2>&1
printf 'bogus rc=%s\n' "$?"
bash scripts/check-cxx-matrix.sh --keep >/dev/null 2>&1
printf 'keep rc=%s\n' "$?"
bash scripts/check-cxx-matrix.sh >/dev/null 2>&1
printf 'plain rc=%s\n' "$?"


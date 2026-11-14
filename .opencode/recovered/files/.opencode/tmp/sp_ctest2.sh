#!/usr/bin/env bash
set -uo pipefail
cd /mnt/f/AEAD/build-deliver
ctest -R "soft_core|constant_time|aead_|key_|core_|gcm_|ocb_|xts_|siv_|cmac_" 2>&1 | tail -5
echo "rc=${PIPESTATUS[0]}"


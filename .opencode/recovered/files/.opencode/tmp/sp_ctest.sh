#!/usr/bin/env bash
set -euo pipefail
cd /mnt/f/AEAD/build-deliver
ctest -R "constant_time|key_|core_|aead_|gcm_|ocb_|xts_|siv_|cmac_" --output-on-failure 2>&1 | tail -40
echo "ctest rc=${PIPESTATUS[0]}"


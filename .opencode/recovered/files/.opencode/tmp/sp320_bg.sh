#!/usr/bin/env bash
# SP320: run the full QEMU matrix in the background (setsid per D-478).
cd /mnt/f/AEAD || exit 1
setsid nohup bash scripts/qemu-matrix.sh --log build/sp320-qemu-matrix-full.log \
    < /dev/null > build/sp320-qemu-matrix-full.out 2>&1 &
echo "started pid=$!"


#!/usr/bin/env bash
# SP236: run the matrix with a log so the constant_time failure detail is kept.
set -u
cd /mnt/f/AEAD || exit 1
timeout 3000 bash scripts/qemu-matrix.sh --backends soft,auto \
    --log build/sp236-matrix-detail.log > build/sp236-matrix-run2.log 2>&1
echo "EXIT=$?" >> build/sp236-matrix-run2.log


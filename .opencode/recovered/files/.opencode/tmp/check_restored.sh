#!/usr/bin/env bash
# Read-only: has the user restored the AEAD tree since 13:40?
set +e
echo "TOP /mnt/f/AEAD:"
ls -la /mnt/f/AEAD
echo "TOP /mnt/f:"
ls /mnt/f
echo "NEW /home/jay dirs since 13:40:"
find /home/jay -maxdepth 2 -type d -newermt "2026-11-11 13:40" 2>/dev/null | head -30
echo "NEW /mnt/f dirs since 13:40 (shallow):"
find /mnt/f -maxdepth 1 -type d -newermt "2026-11-11 13:40" 2>/dev/null
echo "AEAD marker files anywhere shallow since 13:40:"
find /mnt/f -maxdepth 3 -name 'CMakeLists.txt' -newermt "2026-11-11 13:40" 2>/dev/null | head
find /home/jay -maxdepth 3 -name 'sve2_kernels.c' -newermt "2026-11-11 13:40" 2>/dev/null | head
echo DONE


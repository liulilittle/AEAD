#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
grep -E "summary|cases|passed|failed|RESULT|traps|refusals" build/sp320-qemu-matrix-full.log | tail -12


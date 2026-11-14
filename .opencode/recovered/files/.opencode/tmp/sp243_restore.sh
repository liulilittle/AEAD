#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
# Restore wsl-release-native's full-run record; the gate's ctest -R calls
# replaced it (the SP240 PARTIAL rule correctly flagged this).
setsid nohup bash -c 'cd /mnt/f/AEAD/build/wsl-release-native && ctest -j8 > /mnt/f/AEAD/build/sp243-restore.log 2>&1; echo "EXIT=$?" >> /mnt/f/AEAD/build/sp243-restore.log' > /dev/null 2>&1 < /dev/null &
sleep 3
echo launched


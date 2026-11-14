#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
# Restore the record that the premise test truncated: re-run the full suite in
# build/wsl-release-native.  Launched detached so a tool-call teardown cannot
# SIGHUP it (D-478).
setsid nohup bash -c 'cd /mnt/f/AEAD/build/wsl-release-native && ctest -j8 > /mnt/f/AEAD/build/sp240-restore.log 2>&1; echo "EXIT=$?" >> /mnt/f/AEAD/build/sp240-restore.log' > /dev/null 2>&1 < /dev/null &
sleep 3
echo "launched"


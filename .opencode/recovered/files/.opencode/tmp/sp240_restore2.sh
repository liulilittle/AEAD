#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
# The tree's record was truncated twice; restore it by running the full suite.
setsid nohup bash -c 'cd /mnt/f/AEAD/build/wsl-release-native && ctest -j8 > /mnt/f/AEAD/build/sp240-restore2.log 2>&1; echo "EXIT=$?" >> /mnt/f/AEAD/build/sp240-restore2.log' > /dev/null 2>&1 < /dev/null &
sleep 3
echo "launched"


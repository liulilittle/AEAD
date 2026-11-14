#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
# The two broken runs left this tree's LastTest.log clobbered; restore it first.
setsid nohup bash -c 'cd /mnt/f/AEAD/build/wsl-release-native && ctest -j8 > /mnt/f/AEAD/build/sp244-restore.log 2>&1; echo "EXIT=$?" >> /mnt/f/AEAD/build/sp244-restore.log' > /dev/null 2>&1 < /dev/null &
sleep 3
echo launched


#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
ctest --test-dir build/async-usability > /tmp/async.log 2>&1
echo "rc=$?"
tail -12 /tmp/async.log


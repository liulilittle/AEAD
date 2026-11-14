#!/usr/bin/env bash
cd /mnt/f/AEAD/build/async-usability || exit 1
ctest > /tmp/async.log 2>&1
echo "rc=$?" >> /tmp/async.log


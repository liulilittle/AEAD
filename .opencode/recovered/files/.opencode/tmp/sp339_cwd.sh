#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
echo "=== run from repo root ==="
timeout 120 bash tests/oracle/check_kat_coverage.sh > /tmp/sp339_a.log 2>&1
echo "rc=$?"
tail -2 /tmp/sp339_a.log
echo "=== run from /tmp (CWD independence) ==="
cd /tmp || exit 1
timeout 120 bash /mnt/f/AEAD/tests/oracle/check_kat_coverage.sh > /tmp/sp339_b.log 2>&1
echo "rc=$?"
tail -2 /tmp/sp339_b.log


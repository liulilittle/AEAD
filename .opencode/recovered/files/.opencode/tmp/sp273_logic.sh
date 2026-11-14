#!/usr/bin/env bash
set -uo pipefail
fail=0
false || fail=1
echo "fail=$fail"
if [ "$fail" -ne 0 ]; then
    echo "would exit 1"
    exit 1
fi
echo "would exit 0"
exit 0


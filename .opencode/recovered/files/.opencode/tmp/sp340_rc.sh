#!/usr/bin/env bash
# SP340: what is $? after `if cmd; then ... fi` when cmd fails?
set -uo pipefail
if false; then
    echo "then"
fi
echo "after if-false: $?"
if true; then
    echo "then-true"
fi
echo "after if-true: $?"
echo "---"
# correct pattern: capture rc immediately
if false; then
    :
fi
rc=$?
echo "rc after if-false (no local): $?"


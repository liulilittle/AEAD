#!/usr/bin/env bash
# SP275: list every Usage: line and its declared arguments.
cd /mnt/f/AEAD || exit 1
grep -rn '^# Usage:' scripts/*.sh scripts/*.py 2>/dev/null | head -40


#!/usr/bin/env bash
# SP274: probe check-doc-commands.py --target coverage.
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1

echo "=== documented --target occurrences ==="
grep -rn -- '--target' README.md docs/*.md 2>/dev/null | head -20

echo
echo "=== known_targets() source ==="
ls -la build/wsl-release-native/build.ninja 2>&1 | head -2

echo
echo "=== gate output ==="
python3 scripts/check-doc-commands.py 2>&1 | tail -3


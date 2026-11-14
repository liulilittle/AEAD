#!/usr/bin/env bash
# Temporary audit helper: list public API functions declared in headers but not
# defined in the release-native static library.
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1
LIB="${1:-build/wsl-release-native/libaead.a}"
if [ ! -f "$LIB" ]; then
    echo "error: $LIB not built" >&2
    exit 2
fi
nm -g --defined-only "$LIB" | awk '$2=="T"{print $3}' | sort -u > /tmp/defined.txt
for f in include/aead/*.h; do
    grep -oE 'AEAD_API[^(]*\b(aead_[a-z0-9_]+)\(' "$f" \
      | sed -E 's/.*\b(aead_[a-z0-9_]+)\(/\1/' | sort -u \
      | comm -23 - /tmp/defined.txt | sed "s|^|$(basename "$f"): |"
done | tee /tmp/missing.txt
echo "---- missing count: $(wc -l < /tmp/missing.txt)"

#!/usr/bin/env bash
# Bounded C: sweep for any AEAD source archive / copy. Fast, no deep 9p recursion.
set +e
echo "== C: user profile + common dirs, depth-limited =="
for base in "/mnt/c/Users" "/mnt/c/ProgramData" "/mnt/c/Program Files" "/mnt/c/Program Files (x86)" "/mnt/c/Windows/Temp"; do
  [ -d "$base" ] || continue
  echo "-- $base --"
  find "$base" -maxdepth 4 -type d -iname '*aead*' 2>/dev/null | head
  find "$base" -maxdepth 4 -type f -iname '*aead*.tar*' 2>/dev/null | head
  find "$base" -maxdepth 4 -type f -iname '*aead*.zip' 2>/dev/null | head
done
echo "== git repos on C: that could be AEAD (config mentions aead) =="
find "/mnt/c/Users" -maxdepth 5 -name 'HEAD' -path '*.git/*' 2>/dev/null | while read h; do
  repo=$(dirname "$(dirname "$h")")
  grep -qi 'aead' "$repo/.git/config" 2>/dev/null && echo "REF aead: $repo"
done
echo "== done =="


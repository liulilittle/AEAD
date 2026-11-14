#!/usr/bin/env bash
# Read-only: are the /home/jay/xc-* / clonetest .opencode the REAL pre-wipe AEAD
# files (superset of the wiped 2086-line memory.md), or a different project?
# Also: do any of them hold a COMPLETE AEAD tree (newer / with SVE2) we missed?
set +e

echo "===== is each 72KB memory.md actually AEAD content? ====="
for f in /home/jay/xc-150a6ea/.opencode/memory.md \
         /home/jay/xc-36430c1/.opencode/memory.md \
         /home/jay/xc-22876f2/.opencode/memory.md \
         /home/jay/clonetest/.opencode/memory.md ; do
  [ -e "$f" ] || continue
  n=$(wc -l < "$f")
  # AEAD-specific markers that would only be in the AEAD memory file
  aead=$(grep -cE 'aead_|AEAD|sve2|poly1305|ghash' "$f" 2>/dev/null)
  sve=$(grep -cE 'sve2|SVE2' "$f" 2>/dev/null)
  echo "$f  lines=$n  aead-marks=$aead  sve2-marks=$sve"
done

echo
echo "===== same 4 dirs: which other .opencode files + real source tree? ====="
for d in xc-150a6ea xc-36430c1 xc-22876f2 clonetest; do
  r=/home/jay/$d
  echo "--- $d ---"
  ls "$r/.opencode"/*.md 2>/dev/null | sed "s#$r/##" | tr '\n' ' '; echo
  for p in CMakeLists.txt src/core/aead_core.c src/arm/sve2_kernels.c tests/arm/test_arm_sve2_chacha20.c; do
    [ -e "$r/$p" ] && echo "  HAVE  $p" || echo "  MISS  $p"
  done
  files=$(find "$r" -maxdepth 1 -type f 2>/dev/null | wc -l)
  echo "  top-level files=$files"
done

echo
echo "===== any dir under /home/jay that IS the Nov-11 tree (has aead_arm_sve2_sha256 anywhere) ====="
grep -rl 'aead_arm_sve2_sha256' /home/jay 2>/dev/null | head
echo "(blank = the Nov-11 SVE2 kernel work is on NO snapshot)"
echo DONE


#!/usr/bin/env bash
# Read-only, decisive: can a /home/jay snapshot serve as a F:\AEAD restore base?
# For each: is it complete + buildable (CMakeLists present), how fresh, does it
# have the SVE2 kernel / recent SP work?  NO writes, NO delete.
set +e

echo "===== /mnt/f/AEAD restored? (final check) ====="
[ -e /mnt/f/AEAD/src/arm/sve2_kernels.c ] && echo "YES src back" || echo "NO - still wiped"
[ -e /mnt/f/AEAD/CMakeLists.txt ] && echo "YES CMake back" || echo "NO - CMake still gone"
echo

echo "===== candidate restore bases under /home/jay ====="
for d in aead-verify aead-final native-ctrl; do
  r=/home/jay/$d
  echo "--- $r ---"
  # completeness: the 4 roots + kernel dirs that a build needs
  for p in CMakeLists.txt src tests include scripts; do
    [ -e "$r/$p" ] && printf '  HAVE %-18s' "$p" || printf '  MISS %-18s' "$p"
  done; echo
  # does its CMakeLists even reference the aarch64/SVE2 cross-config or src/arm?
  grep -lq 'src/arm' "$r/CMakeLists.txt" 2>/dev/null && echo "  CMake refs src/arm: yes" || echo "  CMake refs src/arm: NO"
  # newest source mtime in the tree (freshness proxy)
  newest=$(find "$r/src" -type f -printf '%T@\n' 2>/dev/null | sort -rn | head -1)
  newest=$(date -d "@${newest%.*}" '+%Y-%m-%d %H:%M' 2>/dev/null)
  echo "  newest src mtime: ${newest:-?}"
  # SVE2 kernel + recent SP markers
  [ -e "$r/src/arm/sve2_kernels.c" ] && echo "  SVE2 kernel: YES" || echo "  SVE2 kernel: NO (pre-SVE2-era)"
  grep -rlq 'aead_arm_sve2_sha256' "$r/src" "$r/tests" 2>/dev/null && echo "  SP241 marker: YES" || echo "  SP241 marker: NO"
  echo
done

echo "===== which candidate is a SUPERSET of the wiped .opencode (2086/3318 lines)? ====="
# the wiped memory.md was 2086 lines; any snapshot with a >=2000-line memory.md is newer
find /home/jay -maxdepth 4 -name memory.md -path '*opencode*' 2>/dev/null -printf '%TY-%m-%d_%TH  %s bytes  %p\n' | sort -rn | head -6
echo
echo "DECISION INPUT: if every candidate is 'SVE2 kernel: NO', the Nov-11 SVE2 tree is not"
echo "on any disk snapshot; the most complete buildable base here is the largest one above."
echo "DONE"


#!/usr/bin/env bash
# Read-only W1 + restore-state check. Note: .opencode/build/scripts mtimes changed
# (21:47 / 22:09) since 16:26 -- did a restore land in the interim?
set +e
echo "NOW: $(date '+%Y-%m-%d %H:%M:%S')"
echo
echo "===== (1) /mnt/f/AEAD top-level ====="
ls -la /mnt/f/AEAD 2>&1
echo
echo "===== (2) core roots present? ====="
for p in CMakeLists.txt src tests include Makefile README.md; do
  [ -e "/mnt/f/AEAD/$p" ] && echo "  HAVE  $p" || echo "  MISS  $p"
done
echo
echo "===== (3) .opencode contents (files, sizes) ====="
find /mnt/f/AEAD/.opencode -maxdepth 2 -type f -printf '%8s  %TY-%m-%d_%TH:%TM  %p\n' 2>&1 | sort -k3 | head -60
echo
echo "===== (4) four W1 files readable via WSL? ====="
for f in memory.md plan.md process.md discover.md; do
  p=/mnt/f/AEAD/.opencode/$f
  if [ -r "$p" ]; then echo "  $f: $(wc -l < "$p") lines, $(wc -c < "$p") bytes"; else echo "  $f: NOT READABLE"; fi
done
echo
echo "===== (5) SVE2 kernel / SP241 marker anywhere in F:\\AEAD ====="
find /mnt/f/AEAD -name 'sve2_kernels.c' 2>/dev/null
grep -rl 'aead_arm_sve2_sha256_blocks' /mnt/f/AEAD 2>/dev/null | head
echo "(blank = no SVE2 kernel on F:)"
echo
echo "===== (6) sp241-recovery assets ====="
ls -la /mnt/f/AEAD/.opencode/sp241-recovery/ 2>&1
echo DONE


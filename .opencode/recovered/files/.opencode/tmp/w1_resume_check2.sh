#!/usr/bin/env bash
# Read-only, bounded, fast. No full-disk grep (that timed out last turn).
set +e
NOW=$(date '+%Y-%m-%d %H:%M:%S')
echo "NOW: $NOW"

echo
echo "===== (1) sp241 assets: any surviving copy? (shallow, named only) ====="
for base in /mnt/f/AEAD /home/jay; do
  find "$base" -maxdepth 4 -type f \
    \( -name 'test_arm_sve2_sha256.c' -o -name 'apply_sp241.py' -o -name 'run_sp241_checks.sh' -o -name 'README.md' \) \
    2>/dev/null | grep -i 'sp241\|sve2_sha256' | head
done
echo "(blank = all SP241 recovery artifacts gone)"
ls -d /mnt/f/AEAD/.opencode/sp241-recovery 2>&1

echo
echo "===== (2) what is this .opencode node project? ====="
echo "-- .gitignore --"; cat /mnt/f/AEAD/.opencode/.gitignore 2>&1
echo "-- package.json --"; cat /mnt/f/AEAD/.opencode/package.json 2>&1
echo "-- tmp/ --"; ls -la /mnt/f/AEAD/.opencode/tmp/ 2>&1 | head -20

echo
echo "===== (3) did a FULL AEAD tree land anywhere after 21:00? ====="
# a restore would bring CMakeLists.txt + src/ ; check /mnt/f and /home/jay shallow
for base in /mnt/f /home/jay; do
  find "$base" -maxdepth 2 -type d -newermt "2026-11-11 21:00" 2>/dev/null \
    | grep -iE 'aead|restore|recover' | head
done
echo "-- any CMakeLists.txt on F: newer than 21:00 --"
find /mnt/f -maxdepth 3 -name CMakeLists.txt -newermt "2026-11-11 21:00" 2>/dev/null | head
echo "(blank = no fresh restored tree)"

echo
echo "===== (4) build/ scripts/ on F: -- real files or stale dentries? ====="
for d in build scripts; do
  n=$(find "/mnt/f/AEAD/$d" -maxdepth 1 -type f 2>/dev/null | wc -l)
  echo "  $d/: $n files (stat-verified)"
done
echo "  src/ : $([ -d /mnt/f/AEAD/src ] && echo PRESENT || echo ABSENT)"

echo
echo "===== (5) four W1 files -- gone? ====="
for f in memory.md plan.md process.md discover.md; do
  [ -e "/mnt/f/AEAD/.opencode/$f" ] && echo "  HAVE $f" || echo "  MISS $f"
done
echo DONE


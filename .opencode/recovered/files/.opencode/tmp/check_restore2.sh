#!/usr/bin/env bash
# Read-only: did a restored AEAD tree appear after the goal resume?
# A "real" tree = has CMakeLists.txt AND src/arm/sve2_kernels.c AND tests/arm.
# NO restore, NO delete.
set +e
echo "NOW: $(date -Iseconds)"
echo "goal updated_at epoch ~1794383346 -> $(date -d @1794383346 2>/dev/null)"
echo

echo "=== /mnt/f/AEAD top now ==="
ls -la /mnt/f/AEAD

echo; echo "=== any dir under /mnt/f or /home/jay that is a full AEAD tree (has src/arm/sve2_kernels.c), ANY mtime ==="
for base in /mnt/f /home/jay; do
  find "$base" -maxdepth 4 -type f -path '*/src/arm/sve2_kernels.c' 2>/dev/null
done

echo; echo "=== CMakeLists.txt that mention aead, newer than 13:36 (after my skeleton) ==="
find /mnt/f /home/jay -maxdepth 4 -name 'CMakeLists.txt' -newermt "2026-11-11 13:36" 2>/dev/null | head -20

echo; echo "=== /mnt/f/AEAD mtime of the 3 surviving subdirs ==="
stat -c '%n  mtime=%y' /mnt/f/AEAD/.opencode /mnt/f/AEAD/build /mnt/f/AEAD/scripts 2>/dev/null
echo DONE


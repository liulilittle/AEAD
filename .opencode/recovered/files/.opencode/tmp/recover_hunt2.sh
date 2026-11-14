#!/usr/bin/env bash
# Read-only recovery sweep #2 (distinct from prior hunt): recycle bin, git bundle,
# archives, worktree. NO deletes, NO restores, NO writes.
set +e

echo "== F:\\$RECYCLE.BIN size / recent =="
du -sh /mnt/f/'$RECYCLE.BIN' 2>/dev/null
find /mnt/f/'$RECYCLE.BIN' -maxdepth 2 -type d 2>/dev/null | head

echo; echo "== any .chk that is large (deleted-but-recycled files) =="
find /mnt/f/'$RECYCLE.BIN' -name '*.chk' -size +1M 2>/dev/null | head -20
find /mnt/f/'$RECYCLE.BIN' -name '*.chk' 2>/dev/null | wc -l

echo; echo "== git bundles / pack files naming aead =="
find /mnt/f -maxdepth 4 -iname '*aead*.bundle' 2>/dev/null | head
find /mnt/f -maxdepth 4 -iname '*.bundle' 2>/dev/null | head

echo; echo "== any .git that could be the AEAD repo (search AEAD-named refs) =="
for g in /mnt/f/.git /mnt/f/AEAD/.git; do
  [ -e "$g" ] && echo "EXISTS: $g"
done
# grep any sibling .git for AEAD paths
find /mnt/f -maxdepth 3 -name 'HEAD' -path '*.git/*' 2>/dev/null | while read h; do
  repo=$(dirname "$(dirname "$h")")
  if grep -qil 'aead\|sve2_kernels\|aead_core' "$repo/.git/config" "$repo/.git/description" 2>/dev/null; then
    echo "REF aead: $repo"
  fi
done

echo; echo "== archives (tar/zip/7z/zst) at F depth<=3, large =="
find /mnt/f -maxdepth 3 -type f \( -iname '*.tar' -o -iname '*.tar.*' -o -iname '*.tgz' -o -iname '*.zip' -o -iname '*.7z' -o -iname '*.rar' \) -size +10M 2>/dev/null | head -20

echo; echo "== the worktree path from process.md =="
for d in /mnt/f/AEAD-wt /mnt/f/AEAD-wt/main-backup-1793093200 /mnt/f/AEAD.bak /mnt/f/AEAD.git; do
  [ -e "$d" ] && echo "EXISTS: $d"
done

echo; echo "== does anything named CMakeLists.txt survive that references sha256_ce/sve2 (AEAD build markers) =="
find /mnt/f -maxdepth 4 -name 'CMakeLists.txt' 2>/dev/null | while read f; do
  if grep -qi 'aead\|sve2_kernels' "$f" 2>/dev/null; then echo "MARKER: $f"; fi
done

echo "== done =="


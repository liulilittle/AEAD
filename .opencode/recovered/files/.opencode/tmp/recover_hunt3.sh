#!/usr/bin/env bash
# Read-only broad recovery sweep (distinct from prior hunts): every /mnt drive,
# sibling project dirs, and the two surviving log files for restore hints.
# NO restore, NO delete.
set +e

sig='aead_core.c'
echo "== signature file aead_core.c across all /mnt drives (depth-limited per drive) =="
for drv in c d e f g; do
  echo "-- /mnt/$drv --"
  [ -d /mnt/$drv ] || { echo "(no such mount)"; continue; }
  # bound: only top 5 levels on the big Windows mounts to avoid 9p slowdown
  find /mnt/$drv -maxdepth 5 -name "$sig" 2>/dev/null | head -20
done

echo; echo "== signature: sve2_kernels.c / pq_keccak.c (the AEAD src markers) =="
for f in sve2_kernels.c pq_keccak.c aead_pq_internal.h; do
  echo "-- $f --"
  find /mnt/f /mnt/e /mnt/d /mnt/g -maxdepth 6 -name "$f" 2>/dev/null | head -20
done

echo; echo "== sibling project dirs on /mnt/f: do any contain 'aead' source? =="
for d in clua corocc crpc il2cpp kcc rtsc rtsc-wt RTTI tctp vgww wsl xtcp dfw; do
  hit=$(find /mnt/f/$d -maxdepth 6 \( -name 'aead_core.c' -o -name 'sve2_kernels.c' \) 2>/dev/null | head -3)
  [ -n "$hit" ] && echo "HIT in /mnt/f/$d: $hit"
done
echo "(no HIT lines above = no sibling holds the AEAD source)"

echo; echo "== any .git or .bundle under /mnt/f that names aead =="
find /mnt/f -maxdepth 4 \( -name '*.bundle' -o -name '*.pack' \) 2>/dev/null | head
for g in $(find /mnt/f -maxdepth 3 -name 'HEAD' -path '*.git/*' 2>/dev/null | head -30); do
  repo=$(dirname "$(dirname "$g")")
  grep -qiE 'aead|sve2' "$repo/.git/config" "$repo/.git/description" 2>/dev/null && echo "REF aead: $repo"
done

echo; echo "== the two surviving logs (restore hints?) =="
echo "---- build/sp231-tls1011-extra.log (first 25) ----"
head -25 /mnt/f/AEAD/build/sp231-tls1011-extra.log 2>/dev/null
echo "---- .opencode/tmp/.../renA-10.srv.log (first 25) ----"
find /mnt/f/AEAD/.opencode/tmp -name 'renA-10.srv.log' 2>/dev/null | head -1 | xargs -r head -25
echo "== done =="


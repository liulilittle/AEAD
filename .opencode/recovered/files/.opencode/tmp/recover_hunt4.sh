#!/usr/bin/env bash
# Read-only, BOUNDED recovery sweep #3. Prior hunts covered /mnt/f (recycle/VSS/
# git/bundle/archive/siblings). This round: the two surviving log files for
# restore hints + tight per-drive bounds that will NOT hit 9p timeouts.
# NO restore, NO delete.
set +e

echo "===== A) surviving log files (restore hints) ====="
L1=/mnt/f/AEAD/build/sp231-tls1011-extra.log
echo "--- $L1 ($(wc -l < "$L1" 2>/dev/null) lines) head 30 ---"
head -30 "$L1" 2>/dev/null
echo "--- tail 15 ---"
tail -15 "$L1" 2>/dev/null
L2=$(find /mnt/f/AEAD/.opencode/tmp -name 'renA-10.srv.log' 2>/dev/null | head -1)
echo "--- $L2 ---"
head -30 "$L2" 2>/dev/null

echo; echo "===== B) bounded C: user-area (NO full C: scan) ====="
for p in /mnt/c/Users /mnt/c/ProgramData /tmp; do
  [ -d "$p" ] || continue
  echo "-- $p --"
  find "$p" -maxdepth 4 \( -name 'aead_core.c' -o -name 'sve2_kernels.c' -o -name 'pq_keccak.c' \) 2>/dev/null | head -10
done
echo "(no lines above = C: user area has no AEAD source)"

echo; echo "===== C) D/E/G shallow (depth 4) ====="
for drv in d e g; do
  [ -d /mnt/$drv ] || continue
  echo "-- /mnt/$drv --"
  find /mnt/$drv -maxdepth 4 -type d -iname 'aead*' 2>/dev/null | head
done

echo; echo "===== D) /home + /mnt/wsl vhdx (WSL distro) ====="
ls /home 2>/dev/null
find /home -maxdepth 4 -type d -iname 'aead*' 2>/dev/null | head
echo "(vhdx is an image, not browsable)"

echo "== done =="


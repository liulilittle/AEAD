#!/usr/bin/env bash
# Read-only, tight: did a restore land anywhere in the last ~90 min?
set +e
echo "NOW: $(date '+%Y-%m-%d %H:%M:%S')"
echo
echo "== /mnt/f/AEAD exact state =="
ls -la /mnt/f/AEAD 2>&1
echo
echo "== any AEAD-named dir/file created since 15:00 anywhere reachable =="
find /mnt/f -maxdepth 3 -iname '*aead*' -newermt "2026-11-11 15:00" 2>/dev/null | head
find /home/jay -maxdepth 3 -iname '*aead*' -newermt "2026-11-11 15:00" 2>/dev/null | head
echo "(blank above = nothing AEAD-named appeared since 15:00)"
echo
echo "== any tree with CMakeLists.txt newer than 15:00 on /mnt/f (a fresh clone/restore) =="
find /mnt/f -maxdepth 3 -name 'CMakeLists.txt' -newermt "2026-11-11 15:00" 2>/dev/null \
  | grep -vE '/(clua|crpc|vgww|kcc|xtcp|dfw|il2cpp|rtsc|tctp|RTTI|corocc)/' | head
echo "(blank = no fresh non-aead-project CMakeLists either)"
echo
echo "== sp241-recovery assets still intact? =="
ls -la /mnt/f/AEAD/.opencode/sp241-recovery/ 2>&1
echo "== four .opencode skeletons still readable? =="
wc -l /mnt/f/AEAD/.opencode/*.md 2>&1
echo DONE


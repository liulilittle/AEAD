#!/usr/bin/env bash
# Read-only: do the /home/jay AEAD snapshots hold a MORE COMPLETE .opencode
# than my post-wipe skeletons?  These snapshots predate the 12:57 wipe.
set +e
for d in aead-verify aead-final native-ctrl sp6b; do
  echo "=== /home/jay/$d/.opencode ==="
  o=/home/jay/$d/.opencode
  if [ ! -d "$o" ]; then echo "  (no .opencode dir)"; continue; fi
  for f in memory.md plan.md process.md discover.md; do
    if [ -e "$o/$f" ]; then
      printf '  %-14s %6s lines  mtime=%s\n' "$f" "$(wc -l < "$o/$f")" "$(stat -c %y "$o/$f" 2>/dev/null)"
    else
      echo "  $f  (absent)"
    fi
  done
  # does it have a backups dir (W3 originals)?
  [ -d "$o/backups" ] && echo "  BACKUPS dir present: $(find "$o/backups" -type f 2>/dev/null | wc -l) files"
  echo
done
echo "== is any of these a SUPERSET of the wiped memory.md (2086 lines)?"
find /home/jay -maxdepth 4 -name memory.md -path '*opencode*' 2>/dev/null -printf '%s bytes  %TY-%m-%d_%TH:%TM  %p\n' | sort -rn | head


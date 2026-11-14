#!/bin/bash
cd /mnt/f/AEAD/build-deliver
LOG=/mnt/f/AEAD/.opencode/tmp/sp240-build.log
cmake --build . > "$LOG" 2>&1
RC=$?
echo "build rc=$RC"
grep -iE "error|warning" "$LOG" | head -20
echo "warnings_found=$(grep -icE 'error|warning' "$LOG")"
echo "--- last lines ---"
tail -3 "$LOG"


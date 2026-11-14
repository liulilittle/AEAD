#!/usr/bin/env bash
set +e
D=/mnt/f/AEAD/.opencode/backups
mkdir -p "$D"
TS=$(date +%Y%m%d-%H%M%S)
echo "TS=$TS"
for f in memory.md plan.md process.md discover.md; do
  src="/mnt/f/AEAD/.opencode/$f"
  dst="$D/$f.$TS.pre-recover"
  if cp "$src" "$dst" 2>/dev/null; then
    echo "  backed: $dst ($(wc -c < "$dst") bytes)"
  else
    echo "  backup FAILED: $f"
  fi
done
echo "recovered_full staged:"
ls -la /mnt/f/AEAD/.opencode/tmp/recovered_full/ 2>&1
echo DONE


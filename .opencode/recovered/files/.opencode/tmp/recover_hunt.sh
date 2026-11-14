#!/usr/bin/env bash
# Read-only recovery hunt for the vanished F:\AEAD tree. NO deletes, NO restores.
set +e
B=/mnt/f/AEAD

echo "== top-level of $B =="
ls -la "$B" 2>/dev/null

echo; echo "== AEAD-ish dirs under /mnt/f (depth 4) =="
find /mnt/f -maxdepth 4 -type d -iname 'aead*' 2>/dev/null

echo; echo "== signature source: sve2_kernels.c (depth 6) =="
find /mnt/f -maxdepth 6 -name 'sve2_kernels.c' 2>/dev/null | head -40

echo; echo "== signature source: aead_core.c (depth 6) =="
find /mnt/f -maxdepth 6 -name 'aead_core.c' 2>/dev/null | head -40

echo; echo "== known worktree / backup dirs =="
for d in /mnt/f/AEAD-wt /mnt/f/AEAD-backup /mnt/f/main-backup-1793093200 /mnt/f/AEAD-wt/main-backup-1793093200; do
  if [ -e "$d" ]; then echo "EXISTS: $d"; ls -la "$d" 2>/dev/null | head; fi
done

echo; echo "== any .opencode memory.md under an AEAD-ish path (depth 6) =="
find /mnt/f -maxdepth 6 -type f -name 'memory.md' -path '*aead*' 2>/dev/null | head -40

echo; echo "== .opencode/backups anywhere (depth 6, AEAD) =="
find /mnt/f -maxdepth 6 -type d -path '*aead*' -name 'backups' 2>/dev/null | head -40

echo; echo "== recent archives at /mnt/f top 2 levels =="
find /mnt/f -maxdepth 2 -type f \( -iname '*.tar' -o -iname '*.tar.zst' -o -iname '*.tar.xz' -o -iname '*.tar.gz' -o -iname '*.tgz' -o -iname '*.zip' -o -iname '*.7z' \) 2>/dev/null | head -40

echo; echo "== any .git under /mnt/f (depth 3) =="
find /mnt/f -maxdepth 3 -name '.git' 2>/dev/null | head -40

echo; echo "== done =="


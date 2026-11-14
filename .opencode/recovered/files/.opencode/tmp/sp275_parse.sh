#!/usr/bin/env bash
cd /mnt/f/AEAD || exit 1
for s in build-wsl.sh check-cxx-overhead.sh check-doc-snippets.sh; do
    echo "=== $s ==="
    grep -n 'case \|while \[\[' "scripts/$s" | head -8
done


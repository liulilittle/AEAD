#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
gcc -O2 -o .opencode/tmp/sp236_cpuid .opencode/tmp/sp236_cpuid.c || exit 1
echo "=== native:"
.opencode/tmp/sp236_cpuid
for cpu in Haswell Skylake-Client Skylake-Server max; do
  echo "=== qemu -cpu $cpu:"
  timeout 60 qemu-x86_64 -cpu "$cpu" .opencode/tmp/sp236_cpuid 2>/dev/null
done


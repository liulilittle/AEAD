set -u
cd /mnt/f/AEAD || exit 1
for d in build-sha-ppc64le build-sha-s390x build-rv-sha \
         build-deliver-ppc64le build-deliver-s390x build-deliver-riscv64; do
    printf '%-26s ' "$d"
    grep -m1 '^CMAKE_SYSTEM_PROCESSOR' "$d/CMakeCache.txt" || echo '(none)'
done


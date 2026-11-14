set -u
cd /mnt/f/AEAD || exit 1
for d in build-sha-s390x build-rv-sha; do
    echo "=== $d serial rerun of the SIGHUP set"
    ( cd "$d" && timeout 560 ctest --rerun-failed -j1 > \
        "/mnt/f/AEAD/build/sp225-$d-serial.log" 2>&1 )
    echo "  rc=$?"
    grep -E 'tests passed' "build/sp225-$d-serial.log" | tail -1
    grep -E 'Failed|\*\*\*' "build/sp225-$d-serial.log" | grep -v Skipped | head -3
done


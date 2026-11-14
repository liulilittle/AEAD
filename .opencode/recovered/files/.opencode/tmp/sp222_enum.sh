set -u
cd /mnt/f/AEAD || exit 1
printf '%-32s %-12s %-19s %-10s %s\n' TREE LASTTEST LASTTEST_MTIME BUILD_TYPE NOTE
for d in build-* build/*/; do
    d=${d%/}
    [ -f "$d/CMakeCache.txt" ] || continue
    bt=$(grep -m1 '^CMAKE_BUILD_TYPE:' "$d/CMakeCache.txt" | sed 's/^[^=]*=//')
    emu=$(grep -m1 '^CMAKE_CROSSCOMPILING_EMULATOR' "$d/CMakeCache.txt" | sed 's/^[^=]*=//' | cut -d';' -f1)
    san=$(grep -m1 '^AEAD_SANITIZE:BOOL=' "$d/CMakeCache.txt" | sed 's/^[^=]*=//')
    lt="$d/Testing/Temporary/LastTest.log"
    if [ -f "$lt" ]; then
        mt=$(date -r "$lt" +%m-%d_%H:%M)
        n=$(grep -c '^[0-9]*/[0-9]* Test' "$lt" 2>/dev/null || echo 0)
        note="tests-logged=$n"
    else
        mt="—"; note="NEVER-RUN"
    fi
    printf '%-32s %-12s %-19s %-10s %s\n' "$d" "$([ -f "$lt" ] && echo yes || echo no)" "$mt" \
        "${bt:-?}${san:+ san=$san}${emu:+ emu=$(basename "$emu")}" "$note"
done


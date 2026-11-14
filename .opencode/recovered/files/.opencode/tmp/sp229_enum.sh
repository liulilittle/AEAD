set -u
cd /mnt/f/AEAD || exit 1
echo "TREE                             LASTTEST              BUILD_TYPE  NOTE"
for d in build-* build/wsl-*; do
    [ -d "$d" ] || continue
    case "$d" in
        build/verify-isa-flags|build/perf-floor-gate|build/sp226-gate) continue ;;
    esac
    lt="$d/Testing/Temporary/LastTest.log"
    if [ -f "$lt" ]; then
        printf '%-33s %s  ' "$d" "$(date -r "$lt" '+%m-%d_%H:%M')"
    else
        printf '%-33s %-20s  ' "$d" "NO-LASTTEST"
    fi
    grep -m1 '^CMAKE_BUILD_TYPE:' "$d/CMakeCache.txt" 2>/dev/null | cut -d= -f2- | tr -d '\n'
    printf '\n'
done


set -u
cd /mnt/f/AEAD || exit 1
P=.opencode/tmp/sp229_probe.c
for opt in -O0 -O1 -O2 -O3; do
    printf '%-4s ' "$opt"
    out=$(gcc $opt -std=c99 -mavx512f -Wsign-conversion -Werror -c "$P" -o /dev/null 2>&1)
    rc=$?
    if [ "$rc" -eq 0 ]; then
        echo "CLEAN"
    else
        echo "WARN: $(printf '%s' "$out" | grep -m1 -oE 'error:.*' | cut -c1-90)"
    fi
done


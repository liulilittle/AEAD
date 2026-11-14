set -u
cd /mnt/f/AEAD || exit 1
for d in aarch64 arm32 mips64 loongarch64; do
    f="build/sp225-build-deliver-$d-suite.log"
    echo "== $d"
    printf '   SIGHUP lines: %s   real Failed: %s\n' \
        "$(grep -c SIGHUP "$f" 2>/dev/null || echo 0)" \
        "$(grep -c 'Failed  ' "$f" 2>/dev/null || echo 0)"
    grep -E 'Failed|\*\*\*' "$f" 2>/dev/null | grep -v Skipped | head -4 | sed 's/^/   /'
done


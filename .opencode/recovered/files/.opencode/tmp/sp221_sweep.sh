set -u
cd /mnt/f/AEAD || exit 1
echo "=== scripts that link against a build artifact:"
grep -ln 'libaead\.a\|libaead\.so' scripts/*.sh scripts/*.py 2>/dev/null
echo
echo "=== scripts that invoke a C/C++ compiler directly:"
grep -lnE '\b(gcc|g\+\+|cc|clang|clang\+\+)[[:space:]]' scripts/*.sh 2>/dev/null
echo
echo "=== ... and whether they mention sanitize/flags inheritance:"
for f in $(grep -lnE '\b(gcc|g\+\+|cc|clang|clang\+\+)[[:space:]]' scripts/*.sh 2>/dev/null); do
    printf '%-42s sanitize=%s flagsmake=%s buildninja=%s\n' "$f" \
        "$(grep -c 'sanitize' "$f")" \
        "$(grep -c 'flags.make' "$f")" \
        "$(grep -c 'build.ninja' "$f")"
done


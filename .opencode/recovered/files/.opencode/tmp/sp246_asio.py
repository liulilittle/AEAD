import io, os

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'scripts', 'test-tls-asio.sh')
s = io.open(p, encoding='utf-8', newline='').read()

HELPER = '''
# Write the set of registered tests this gate deliberately does NOT run, so
# scripts/check-tree-coverage.sh can tell an intentional subset from a partial
# run.  Names come from CTestTestfile.cmake -- never from `ctest -N`, which
# would overwrite the log the marker qualifies.
write_exclusions() {
    local build_dir="$1" pat="$2"
    local reg ran
    reg=$(grep -rhoE 'add_test\\(\\s*[A-Za-z0-9_-]+' "$build_dir/tests" 2>/dev/null \\
          | sed 's/.*add_test(\\s*//' | sort -u || true)
    [ -n "$reg" ] || return 0
    ran=$(printf '%s\\n' "$reg" | grep -E "$pat" | sort -u || true)
    local missing
    missing=$(printf '%s\\n' "$reg" | comm -23 - <(printf '%s\\n' "$ran") || true)
    if [ -z "$missing" ]; then
        rm -f "$build_dir/Testing/Temporary/excluded-tests.txt"
        return 0
    fi
    {
        printf '# tests this gate deliberately does not run (intentional subset)\\n'
        printf '# (consumed by scripts/check-tree-coverage.sh)\\n'
        printf 'excluded=%s\\n' "$(printf '%s ' $missing)"
        printf 'reason=%s\\n' "gate runs a scoped ctest -R selection"
    } > "$build_dir/Testing/Temporary/excluded-tests.txt"
}
'''

if 'write_exclusions' not in s:
    idx = s.find('echo "-- [2/3] ctest')
    s = s[:idx] + HELPER + '\n' + s[idx:]

old = '''(
    cd "$BUILD_DIR"
    "$CTEST" -R 'tls_asio|net_echo' --output-on-failure
)'''
new = old + '''
# The -R selection above is intentional; record what it excludes.
write_exclusions "$BUILD_DIR" 'tls_asio|net_echo\''''
if old not in s:
    print('ANCHOR NOT FOUND')
else:
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('test-tls-asio.sh updated')


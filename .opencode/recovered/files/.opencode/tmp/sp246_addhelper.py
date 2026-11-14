import io, os

# Add a write_exclusions() helper + marker write to the three scoped gates.
# Each gate runs an intentional ctest SUBSET, so its LastTest.log legitimately
# covers fewer tests than are registered.  Without a marker the coverage gate
# calls that PARTIAL; with it, the gate reports the documented exclusion.

HELPER = '''
# Write the set of registered tests this gate deliberately does NOT run, so
# scripts/check-tree-coverage.sh can tell an intentional subset from a partial
# run.  The names are read from CTestTestfile.cmake -- never from `ctest -N`,
# which would overwrite the very log the marker qualifies.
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
        printf 'excluded=%s\\n' "$(printf '%s' $missing)"
        printf 'reason=%s\\n' "gate runs a scoped ctest -R/-E selection"
    } > "$build_dir/Testing/Temporary/excluded-tests.txt"
}
'''

files = {
    'scripts/sp5-tls-gate.sh': ('BUILD_DIR', 'tls', '    ctest --test-dir "${BUILD_DIR}" -R tls --output-on-failure \\\n        || fail "ctest failed"'),
    'scripts/tls-legacy-gate.sh': ('BUILD_DIR', 'tls|kdf|sp5|cxx|api_core', None),
}

for fn, (var, pat, anchor) in files.items():
    p = os.path.join('/mnt/f/AEAD', fn)
    s = io.open(p, encoding='utf-8', newline='').read()
    if 'write_exclusions' in s:
        print('%s: already has helper' % fn)
        continue
    # insert the helper before the first ctest call
    idx = s.find('echo "== [2/3] ctest')
    if idx == -1:
        print('%s: anchor not found' % fn)
        continue
    s = s[:idx] + HELPER + '\n' + s[idx:]
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('%s: helper inserted' % fn)


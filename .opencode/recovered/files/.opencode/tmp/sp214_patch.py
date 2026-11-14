import io

p = 'scripts/verify-isa-flags.sh'
s = io.open(p, encoding='utf-8', newline='').read()

old_x86 = '''    if [ "${shared_flags}" = "-" ]; then
        echo "  FAIL  ${base} has no aead_shared compile command (shared target missing?)"
        FAILURES=$((FAILURES + 1))
    else
        SHARED_SEEN=$((SHARED_SEEN + 1))
        if [ "${shared_flags}" != "${static_flags}" ]; then
            echo "  FAIL  ${base} static/shared options differ: '${static_flags}' vs '${shared_flags}'"
            FAILURES=$((FAILURES + 1))
        fi
    fi
'''
new_x86 = '''    if [ "${shared_flags}" = "-" ]; then
        echo "  FAIL  ${base} has no aead_shared compile command (AEAD_BUILD_SHARED=ON here)"
        FAILURES=$((FAILURES + 1))
    else
        SHARED_SEEN=$((SHARED_SEEN + 1))
    fi
    check_parity "${base}" "${static_flags}" "${shared_flags}"
'''
assert old_x86 in s
s = s.replace(old_x86, new_x86, 1)

# aarch64 loop: read three columns and assert parity as well.
old_arm = '''ARM_OUT=$(flags_for "${WORK}/build-arm" "src/arm")'''
assert old_arm in s
s = s.replace(
    'while IFS=$\'\\t\' read -r src flags; do\n    [ -n "${src}" ] || continue\n    base="$(basename "${src}")"\n    [ "${VERBOSE}" -eq 1 ] && printf \'  flags %-20s %s\\n\' "${base}" "${flags}"\n    # The -march= VALUE',
    'while IFS=$\'\\t\' read -r src flags shared_flags; do\n    [ -n "${src}" ] || continue\n    base="$(basename "${src}")"\n    [ "${VERBOSE}" -eq 1 ] && printf \'  flags %-20s %s\\n\' "${base}" "${flags}"\n    check_parity "${base}" "${flags}" "${shared_flags}"\n    # The -march= VALUE',
    1)

old_cross = '''    while IFS=$'\\t' read -r src flags; do
        [ -n "${src}" ] || continue
        base="$(basename "${src}")"
        [ "${VERBOSE}" -eq 1 ] && printf '  flags %-24s %s\\n' "${base}" "${flags}"
        arch_expect "${label}" "${base}" "${flags}"'''
new_cross = '''    while IFS=$'\\t' read -r src flags shared_flags; do
        [ -n "${src}" ] || continue
        base="$(basename "${src}")"
        [ "${VERBOSE}" -eq 1 ] && printf '  flags %-24s %s\\n' "${base}" "${flags}"
        check_parity "${base}" "${flags}" "${shared_flags}"
        arch_expect "${label}" "${base}" "${flags}"'''
assert old_cross in s
s = s.replace(old_cross, new_cross, 1)

io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('patched x86 parity block, aarch64 loop, cross loop')


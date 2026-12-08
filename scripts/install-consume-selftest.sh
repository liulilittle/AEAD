#!/usr/bin/env bash
# Negative controls for scripts/install-consume.sh.
#
# Each control reverts ONE of the five defects the gate was built to catch and
# asserts that the gate fails.  A gate that passes on a broken install tree is
# worthless, and all five of these defects were real at some point in this
# session.
set -u
cd "$(cd "$(dirname "$0")/.." && pwd)" || exit 1

BK=.opencode/tmp/icbak
mkdir -p "$BK"
cp CMakeLists.txt "$BK/CMakeLists.txt"
cp cmake/aeadConfig.cmake.in "$BK/aeadConfig.cmake.in"

restore() {
    cp "$BK/CMakeLists.txt" CMakeLists.txt
    cp "$BK/aeadConfig.cmake.in" cmake/aeadConfig.cmake.in
}

run_gate() {
    bash scripts/install-consume.sh > /tmp/ic_neg.log 2>&1
    echo $?
}

pass=0
fail=0

check() {
    local label="$1" want="$2" got="$3"
    if [ "$got" = "$want" ]; then
        printf '  %-46s rc=%s as expected\n' "$label" "$got"
        pass=$((pass+1))
    else
        printf '  %-46s rc=%s EXPECTED %s\n' "$label" "$got" "$want"
        fail=$((fail+1))
    fi
}

echo "=== baseline (must pass) ==="
check "unmodified tree" 0 "$(run_gate)"

echo "=== control 1: no aeadConfig.cmake installed ==="
python3 - <<'PY'
import io
p = 'CMakeLists.txt'
s = io.open(p, encoding='utf-8').read()
s = s.replace('''install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/aeadConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/aeadConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/aead")''', '')
io.open(p, 'w', encoding='utf-8').write(s)
PY
check "config files not installed" 1 "$(run_gate)"
restore

echo "=== control 2: project version disagrees with the header ==="
python3 - <<'PY'
import io
p = 'CMakeLists.txt'
s = io.open(p, encoding='utf-8').read()
s = s.replace('        VERSION 1.0.0', '        VERSION 0.0.0', 1)
io.open(p, 'w', encoding='utf-8').write(s)
PY
check "CMake version 0.0.0 vs header 1.0.0" 1 "$(run_gate)"
restore

echo "=== control 3: C++ target exported under the wrong name ==="
python3 - <<'PY'
import io
p = 'CMakeLists.txt'
s = io.open(p, encoding='utf-8').read()
s = s.replace('set_target_properties(aead_cxx PROPERTIES EXPORT_NAME cxx)', '')
io.open(p, 'w', encoding='utf-8').write(s)
PY
check "aead::aead_cxx instead of aead::cxx" 1 "$(run_gate)"
restore

echo "=== control 4: aead_VERSION left empty in the config ==="
python3 - <<'PY'
import io
p = 'cmake/aeadConfig.cmake.in'
s = io.open(p, encoding='utf-8').read()
s = s.replace('set(aead_VERSION "@PROJECT_VERSION@")',
              'set(aead_VERSION "${PACKAGE_VERSION}")')
io.open(p, 'w', encoding='utf-8').write(s)
PY
check "aead_VERSION uses undefined PACKAGE_VERSION" 1 "$(run_gate)"
restore

echo "=== control 5: public headers not installed ==="
python3 - <<'PY'
import io
p = 'CMakeLists.txt'
s = io.open(p, encoding='utf-8').read()
s = s.replace('''install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/aead"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp")''',
              '''install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/aead"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        FILES_MATCHING PATTERN "aead.h" PATTERN "aead.hpp")''')
io.open(p, 'w', encoding='utf-8').write(s)
PY
check "only aead.h/aead.hpp installed" 1 "$(run_gate)"
restore

echo "=== restored; final baseline ==="
check "restored tree" 0 "$(run_gate)"

echo
echo "RESULT: $pass as expected, $fail unexpected"
[ "$fail" -eq 0 ]

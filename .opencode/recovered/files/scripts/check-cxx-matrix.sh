#!/usr/bin/env bash
# Compile-matrix check for include/aead/aead.hpp.
#
# Every combination is compiled with the full strict warning set and -Werror:
#
#   4 language standards x 2 compilers
#   + -fno-exceptions (C++11, both compilers)
#   + -fno-rtti       (C++11, both compilers)
#   + -fno-exceptions -fno-rtti together, all four standards, both compilers
#   + AEAD_CPP_THROW defined (exceptions ON), all four standards, both compilers
#
# Usage: scripts/check-cxx-matrix.sh [--keep]
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
OUT_DIR="${ROOT_DIR}/.opencode/tmp/b-cxx"

WARN=(-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion
      -Wsign-conversion -Wcast-align)

mkdir -p "${OUT_DIR}"

cat > "${OUT_DIR}/tu.cpp" <<'EOF'
#include <aead/aead.hpp>

/* Touch the API so nothing is optimised away before the ABI checks fire. */
int main()
{
    aead::key k;
    (void)k;
    return static_cast<int>(aead::alg_count() & 0u);
}
EOF

pass=0
fail=0

run() {
    local label="$1"; shift
    local cc="$1"; shift
    local std="$1"; shift
    local extra=("$@")

    local out="${OUT_DIR}/tu-${cc}-${std//+/p}"
    local i=0
    for e in "${extra[@]:-}"; do
        if [ -n "${e}" ]; then out="${out}-${i}"; fi
        i=$((i + 1))
    done
    out="${out}.o"

    if "${cc}" "-std=${std}" "${WARN[@]}" ${extra[@]+"${extra[@]}"} \
        -I"${ROOT_DIR}/include" \
        -c "${OUT_DIR}/tu.cpp" -o "${out}" 2>"${OUT_DIR}/err.log"; then
        printf '  PASS  %-58s %s\n' "${label}" ""
        pass=$((pass + 1))
    else
        printf '  FAIL  %-58s\n' "${label}"
        sed -n '1,20p' "${OUT_DIR}/err.log"
        fail=$((fail + 1))
    fi
}

for std in c++11 c++14 c++17 c++20; do
    for cc in g++ clang++; do
        run "baseline: ${cc} -std=${std}" "${cc}" "${std}"
    done
done

for cc in g++ clang++; do
    run "no-exceptions: ${cc} -std=c++11 -fno-exceptions" "${cc}" c++11 -fno-exceptions
    run "no-rtti: ${cc} -std=c++11 -fno-rtti" "${cc}" c++11 -fno-rtti
done

for std in c++11 c++14 c++17 c++20; do
    for cc in g++ clang++; do
        run "no-exc+no-rtti: ${cc} -std=${std}" "${cc}" "${std}" -fno-exceptions -fno-rtti
        run "AEAD_CPP_THROW: ${cc} -std=${std}" "${cc}" "${std}" -DAEAD_CPP_THROW
    done
done

echo
echo "PASS=${pass} FAIL=${fail}"
[ "${fail}" -eq 0 ]

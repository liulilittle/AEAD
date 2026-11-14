#!/usr/bin/env bash
#
# Compile every documentation snippet, and run the ones that have a main().
#
# The snippets live in docs/snippets/ and are referenced from the bilingual
# guides, so a snippet that stops compiling is a documentation defect that this
# script turns into a build failure.
#
# Every snippet is compiled TWICE: as C99 (C files) or C++11 (C++ files), and
# again with the C++ header under -fno-exceptions where applicable.  The C++
# files are also compiled with the full strict warning set used by the project,
# so a snippet that only compiles with warnings disabled is rejected.
#
# Usage: scripts/check-doc-snippets.sh [--build-dir DIR] [--run]
#
#   --build-dir DIR  library build directory (default .opencode/tmp/b-cxx/build)
#   --run            also execute the snippets that have a main()
#
# Exit codes: 0 = every snippet compiled (and ran), 1 = a snippet failed,
#             2 = the library archive was not found.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/.opencode/tmp/b-cxx/build"
OUT_DIR="${ROOT_DIR}/.opencode/tmp/b-cxx/doc-snippets"
RUN=0

while [ $# -gt 0 ]; do
    case "$1" in
        --build-dir) shift; BUILD_DIR="${1:-}" ;;
        --build-dir=*) BUILD_DIR="${1#*=}" ;;
        --run) RUN=1 ;;
        -h|--help) sed -n '2,18p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "error: unknown argument '$1'" >&2; exit 2 ;;
    esac
    shift
done

LIB="${BUILD_DIR}/libaead.a"
if [ ! -f "${LIB}" ]; then
    echo "error: ${LIB} not found; build the library first:" >&2
    echo "       cmake --build ${BUILD_DIR}" >&2
    exit 2
fi

mkdir -p "${OUT_DIR}"

C_WARN=(-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion
        -Wsign-conversion -Wcast-align -Wstrict-prototypes
        -Wmissing-prototypes)
CXX_WARN=(-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion
          -Wsign-conversion -Wcast-align)

pass=0
fail=0
ran=0

for src in "${ROOT_DIR}"/docs/snippets/snippet_*; do
    [ -e "${src}" ] || continue
    base="$(basename "${src}")"
    name="${base%.*}"

    case "${src}" in
        *.c)
            out="${OUT_DIR}/${name}"
            if gcc -std=c99 "${C_WARN[@]}" -I"${ROOT_DIR}/include" "${src}" \
                   "${LIB}" -o "${out}" 2>"${OUT_DIR}/${name}.err"; then
                printf '  COMPILE  %-34s C99\n' "${base}"
                pass=$((pass + 1))
            else
                printf '  FAIL     %-34s C99\n' "${base}"
                sed -n '1,15p' "${OUT_DIR}/${name}.err"
                fail=$((fail + 1))
                continue
            fi
            ;;
        *.cpp)
            out="${OUT_DIR}/${name}"
            if g++ -std=c++11 "${CXX_WARN[@]}" -I"${ROOT_DIR}/include" \
                   "${src}" "${LIB}" -o "${out}" 2>"${OUT_DIR}/${name}.err"; then
                printf '  COMPILE  %-34s C++11\n' "${base}"
                pass=$((pass + 1))
            else
                printf '  FAIL     %-34s C++11\n' "${base}"
                sed -n '1,15p' "${OUT_DIR}/${name}.err"
                fail=$((fail + 1))
                continue
            fi

            # The same snippet must also build without exception support,
            # except the one that exists to demonstrate throwing.
            case "${name}" in
                *throw*)
                    ;;
                *)
                    if g++ -std=c++11 "${CXX_WARN[@]}" -fno-exceptions \
                           -fno-rtti -I"${ROOT_DIR}/include" "${src}" "${LIB}" \
                           -o "${out}-noexc" 2>"${OUT_DIR}/${name}-noexc.err"; then
                        printf '  COMPILE  %-34s C++11 no-exceptions no-rtti\n' \
                               "${base}"
                        pass=$((pass + 1))
                    else
                        printf '  FAIL     %-34s C++11 no-exceptions no-rtti\n' \
                               "${base}"
                        sed -n '1,15p' "${OUT_DIR}/${name}-noexc.err"
                        fail=$((fail + 1))
                    fi
                    ;;
            esac
            ;;
        *)
            continue
            ;;
    esac

    if [ "${RUN}" -eq 1 ] && [ -x "${out}" ]; then
        if "${out}" >"${OUT_DIR}/${name}.out" 2>&1; then
            printf '  RUN      %-34s ok\n' "${base}"
            ran=$((ran + 1))
        else
            printf '  RUN FAIL %-34s\n' "${base}"
            sed -n '1,15p' "${OUT_DIR}/${name}.out"
            fail=$((fail + 1))
        fi
    fi
done

echo
echo "compiled=${pass} run=${ran} failed=${fail}"
[ "${fail}" -eq 0 ]

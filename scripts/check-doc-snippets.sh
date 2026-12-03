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
#        [--run-timeout SECONDS]
#
#   --build-dir DIR       library build directory (default build/wsl-release-native)
#   --run                 also execute the snippets that have a main()
#   --run-timeout SECONDS per-snippet execution limit (default 60); a snippet
#                         that exceeds it fails the gate instead of hanging it
#
# Exit codes: 0 = every snippet compiled (and ran), 1 = a snippet failed,
#             2 = the library archive was not found.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
# Round 580: the default pointed at .opencode/tmp/b-cxx/build, which no script
# configures, so the documented no-argument run always exited 2.  Use the same
# release tree default as scripts/perf-floor-gate.sh.
BUILD_DIR="${ROOT_DIR}/build/wsl-release-native"
OUT_DIR="${ROOT_DIR}/.opencode/tmp/b-cxx/doc-snippets"
RUN=0
RUN_TIMEOUT=60

while [ $# -gt 0 ]; do
    case "$1" in
        --build-dir) shift; BUILD_DIR="${1:-}" ;;
        --build-dir=*) BUILD_DIR="${1#*=}" ;;
        --run) RUN=1 ;;
        --run-timeout) shift; RUN_TIMEOUT="${1:-}" ;;
        --run-timeout=*) RUN_TIMEOUT="${1#*=}" ;;
        -h|--help) sed -n '2,20p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "error: unknown argument '$1'" >&2; exit 2 ;;
    esac
    shift
done

case "${RUN_TIMEOUT}" in
    ''|*[!0-9]*|0)
        echo "error: --run-timeout must be a positive integer" >&2
        exit 2
        ;;
esac

LIB="${BUILD_DIR}/libaead.a"
if [ ! -f "${LIB}" ]; then
    echo "error: ${LIB} not found; build the library first:" >&2
    echo "       cmake --build ${BUILD_DIR}" >&2
    exit 2
fi

# Running this gate standalone against a stale archive silently verifies the
# snippets against yesterday's API (measured: build/wsl-release-native was 20h
# behind src/).  build-all.sh builds native first, so a stale archive here
# means the gate was invoked out of band.
newest_input=$(
    find "${ROOT_DIR}/src" "${ROOT_DIR}/include" "${ROOT_DIR}/tests" \
         -type f \( -name '*.c' -o -name '*.h' -o -name '*.cpp' \) \
         -newer "${LIB}" -print -quit 2>/dev/null
)
if [ -n "${newest_input}" ]; then
    echo "warning: ${LIB} is older than ${newest_input#"${ROOT_DIR}/"}" >&2
    echo "warning: the snippets are being checked against a stale archive;" >&2
    echo "warning: rebuild with: cmake --build ${BUILD_DIR}" >&2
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
        # A snippet is arbitrary documented code; one that loops forever must
        # fail the gate, not wedge the whole build.  `rc=0 ... || rc=$?` keeps
        # `set -e` from killing this script on the timeout path.
        rc=0
        timeout "${RUN_TIMEOUT}" "${out}" >"${OUT_DIR}/${name}.out" 2>&1 || rc=$?
        if [ "${rc}" -eq 0 ]; then
            printf '  RUN      %-34s ok\n' "${base}"
            ran=$((ran + 1))
        elif [ "${rc}" -eq 124 ]; then
            printf '  RUN FAIL %-34s timed out after %ss\n' \
                   "${base}" "${RUN_TIMEOUT}"
            sed -n '1,15p' "${OUT_DIR}/${name}.out"
            fail=$((fail + 1))
        else
            printf '  RUN FAIL %-34s rc=%d\n' "${base}" "${rc}"
            sed -n '1,15p' "${OUT_DIR}/${name}.out"
            fail=$((fail + 1))
        fi
    fi
done

echo
echo "compiled=${pass} run=${ran} failed=${fail}"
if [ "${fail}" -ne 0 ]; then
    exit 1
fi
# An empty snippet directory would otherwise print compiled=0 failed=0 and
# exit 0 -- a green gate that checked nothing (measured before this guard).
if [ "${pass}" -eq 0 ]; then
    echo "RESULT: FAIL -- no documentation snippet was compiled; the scan is not working"
    exit 1
fi
echo "RESULT: PASS -- ${pass} snippet compilation(s), ${ran} execution(s)"

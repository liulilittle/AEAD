













SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/.opencode/tmp/b-cxx/build"
REPS=31

while [ $# -gt 0 ]; do
    case "$1" in
        --build-dir) shift; BUILD_DIR="${1:-}" ;;
        --build-dir=*) BUILD_DIR="${1#*=}" ;;
        --reps) shift; REPS="${1:-9}" ;;
        --reps=*) REPS="${1#*=}" ;;
        -h|--help) sed -n '2,13p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "error: unknown argument '$1'" >&2; exit 2 ;;
    esac
    shift
done

# The benchmark parses its repetitions with strtol and SILENTLY falls back to
# 31 when the value is not a positive integer (bench_cxx_overhead.cpp:126-128),
# so `--reps notanumber` would print "median of notanumber" while actually
# running 31 -- the label would be a lie.  Validate here so the user learns
# immediately, and the printed label always matches what ran.
case "${REPS}" in
    ''|*[!0-9]*) echo "error: --reps needs a positive integer, got '${REPS}'" >&2; exit 2 ;;
esac


BENCH="${BUILD_DIR}/tests/cxx/bench_cxx_overhead"

if [ ! -x "${BENCH}" ]; then
    echo "== building bench_cxx_overhead in ${BUILD_DIR}"
    if ! cmake --build "${BUILD_DIR}" --parallel --target bench_cxx_overhead; then
        echo "error: build failed" >&2
        exit 2
    fi
fi

fail=0
for size in 65536 8192; do
    echo "== ${size} bytes, median of ${REPS}"
    if ! "${BENCH}" "${size}" "${REPS}"; then
        fail=1
    fi
    echo
done

if [ "${fail}" -ne 0 ]; then
    echo "RESULT: FAIL -- C++ facade overhead exceeded 2%"
    exit 1
